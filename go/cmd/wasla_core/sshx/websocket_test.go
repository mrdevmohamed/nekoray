// WebSocket dialer tests (SSH Phase 2d, design §3.5).
//
// The end-to-end tests run a real WS server (coder/websocket —
// already in wasla_core's module graph, sing-box's v2raywebsocket
// uses it under the hood via sagernet/ws) on 127.0.0.1: the ws
// chain link must upgrade, send BINARY frames, and carry bytes
// both ways; a wrong path must fail the dial, and the wss link
// must build a TLS config and complete a TLS+WS upgrade.
package sshx

import (
	"context"
	"net"
	"net/http"
	"net/http/httptest"
	"net/netip"
	"strconv"
	"strings"
	"testing"
	"time"

	"github.com/coder/websocket"
	"github.com/sagernet/sing/common/logger"
	M "github.com/sagernet/sing/common/metadata"
	N "github.com/sagernet/sing/common/network"
)

func TestBuildWSOptions(t *testing.T) {
	// Defaults: path "/" and Host = front host.
	def := buildWSOptions(&TransportOptions{}, "front.example.com")
	if def.Path != "/" {
		t.Fatalf("default path = %q, want /", def.Path)
	}
	if got := def.Headers.Build().Get("Host"); got != "front.example.com" {
		t.Fatalf("default Host = %q, want front.example.com", got)
	}
	if def.MaxEarlyData != 0 {
		t.Fatalf("MaxEarlyData = %d, want 0 (not needed for SSH)", def.MaxEarlyData)
	}

	// Explicit path/host/headers; an explicit Host entry in
	// ws_headers wins over the default.
	opts := buildWSOptions(&TransportOptions{
		WSPath:    "/tunnel",
		WSHost:    "cdn.example.com",
		WSHeaders: map[string]string{"User-Agent": "Wasla/2.0", "X-Custom": "1"},
	}, "front.example.com")
	if opts.Path != "/tunnel" {
		t.Fatalf("path = %q, want /tunnel", opts.Path)
	}
	headers := opts.Headers.Build()
	if got := headers.Get("Host"); got != "cdn.example.com" {
		t.Fatalf("Host = %q, want cdn.example.com", got)
	}
	if got := headers.Get("User-Agent"); got != "Wasla/2.0" {
		t.Fatalf("User-Agent = %q, want Wasla/2.0", got)
	}
	if got := headers.Get("X-Custom"); got != "1" {
		t.Fatalf("X-Custom = %q, want 1", got)
	}

	// Nil transport: still a usable default (path "/" + front host).
	nilOpts := buildWSOptions(nil, "front.example.com")
	if nilOpts.Path != "/" || nilOpts.Headers.Build().Get("Host") != "front.example.com" {
		t.Fatalf("nil transport options = %+v, want path / + front host", nilOpts)
	}

	// ws_headers Host overrides the default Host.
	override := buildWSOptions(&TransportOptions{
		WSHost:    "ignored.example.com",
		WSHeaders: map[string]string{"Host": "override.example.com"},
	}, "front.example.com")
	if got := override.Headers.Build().Get("Host"); got != "override.example.com" {
		t.Fatalf("ws_headers Host = %q, want override.example.com", got)
	}
}

func TestValidateWSOptions(t *testing.T) {
	if err := validateWSOptions(nil); err != nil {
		t.Fatalf("nil transport must be valid: %v", err)
	}
	if err := validateWSOptions(&TransportOptions{}); err != nil {
		t.Fatalf("empty WS options must be valid: %v", err)
	}
	if err := validateWSOptions(&TransportOptions{WSPath: "/"}); err != nil {
		t.Fatalf("path / must be valid: %v", err)
	}
	if err := validateWSOptions(&TransportOptions{WSPath: "/ws", WSHost: "cdn.example.com"}); err != nil {
		t.Fatalf("path /ws + bare host must be valid: %v", err)
	}
	// A path without a leading slash would be silently rewritten
	// to "/ws" by the client — fail loudly instead of guessing.
	if err := validateWSOptions(&TransportOptions{WSPath: "ws"}); err == nil {
		t.Fatalf("path without a leading slash must error")
	}
	// A Host header with a slash, whitespace, or a scheme is not
	// a bare host — it would corrupt the upgrade request line.
	for _, host := range []string{"cdn.example.com/ws", "cdn.example.com ", "https://cdn.example.com"} {
		if err := validateWSOptions(&TransportOptions{WSHost: host}); err == nil {
			t.Fatalf("ws_host %q must error", host)
		}
	}
}

// wsEchoRecord is what one echo connection observed server-side.
type wsEchoRecord struct {
	gotHost string
	gotType websocket.MessageType
	gotMsg  []byte
}

// wsEchoHandler is a minimal WS server handler for the link tests:
// it only accepts the configured path, records the Host header it
// saw, and echoes one binary message back. Non-binary messages are
// an error — the bridge contract is binary frames only.
func wsEchoHandler(t *testing.T, path string, rec *wsEchoRecord) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != path {
			http.NotFound(w, r)
			return
		}
		rec.gotHost = r.Host
		c, err := websocket.Accept(w, r, &websocket.AcceptOptions{InsecureSkipVerify: true})
		if err != nil {
			t.Logf("ws accept failed: %v", err)
			return
		}
		defer c.CloseNow()
		ctx, cancel := context.WithTimeout(r.Context(), 5*time.Second)
		defer cancel()
		msgType, msg, err := c.Read(ctx)
		if err != nil {
			t.Logf("ws read failed: %v", err)
			return
		}
		rec.gotType = msgType
		rec.gotMsg = msg
		if err := c.Write(ctx, websocket.MessageBinary, []byte("world")); err != nil {
			t.Logf("ws write failed: %v", err)
		}
		// Keep the connection open briefly so the client can read
		// the echo before the handler returns and closes it.
		time.Sleep(200 * time.Millisecond)
	}
}

// testServerAddr converts an httptest server URL into an
// M.Socksaddr (scheme http:// or https://).
func testServerAddr(t *testing.T, url string) M.Socksaddr {
	t.Helper()
	rest := strings.TrimPrefix(strings.TrimPrefix(url, "http://"), "https://")
	host, portStr, err := net.SplitHostPort(rest)
	if err != nil {
		t.Fatalf("parse test server URL %q: %v", url, err)
	}
	addr, err := netip.ParseAddr(host)
	if err != nil {
		t.Fatalf("parse test server host %q: %v", host, err)
	}
	portNum, err := strconv.Atoi(portStr)
	if err != nil {
		t.Fatalf("parse test server port %q: %v", portStr, err)
	}
	return M.Socksaddr{Addr: addr, Port: uint16(portNum)}
}

func TestWSLinkEndToEnd(t *testing.T) {
	rec := &wsEchoRecord{}
	srv := httptest.NewServer(wsEchoHandler(t, "/ws", rec))
	defer srv.Close()

	transport := &TransportOptions{
		Type:      "ws",
		WSPath:    "/ws",
		WSHost:    "cdn.example.com",
		WSHeaders: map[string]string{"User-Agent": "Wasla/2.0"},
	}
	serverAddr := testServerAddr(t, srv.URL)
	dialer, err := buildChain(context.Background(), logger.NOP(), testDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(ws) failed: %v", err)
	}
	conn, err := dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr)
	if err != nil {
		t.Fatalf("ws dial failed: %v", err)
	}
	defer conn.Close()
	// The client must send a BINARY frame (the bridge contract).
	if _, err := conn.Write([]byte("hello")); err != nil {
		t.Fatalf("ws write failed: %v", err)
	}
	conn.SetReadDeadline(time.Now().Add(5 * time.Second))
	buf := make([]byte, 64)
	n, err := conn.Read(buf)
	if err != nil || string(buf[:n]) != "world" {
		t.Fatalf("ws read = %q, %v — want the binary echo \"world\"", buf[:n], err)
	}
	// Give the server handler time to record the message.
	time.Sleep(300 * time.Millisecond)
	if rec.gotType != websocket.MessageBinary {
		t.Fatalf("server saw message type %v, want binary", rec.gotType)
	}
	if string(rec.gotMsg) != "hello" {
		t.Fatalf("server saw message %q, want hello", rec.gotMsg)
	}
	if rec.gotHost != "cdn.example.com" {
		t.Fatalf("server saw Host %q, want cdn.example.com", rec.gotHost)
	}
}

// A path the server does not serve must fail the dial (the
// upgrade gets a 404, not a 101) — never a silent fall-through to
// an SSH handshake on a plain HTTP error page.
func TestWSLinkRejectsWrongPath(t *testing.T) {
	srv := httptest.NewServer(wsEchoHandler(t, "/ws", &wsEchoRecord{}))
	defer srv.Close()

	transport := &TransportOptions{Type: "ws", WSPath: "/wrong"}
	serverAddr := testServerAddr(t, srv.URL)
	dialer, err := buildChain(context.Background(), logger.NOP(), testDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(ws) failed: %v", err)
	}
	if _, err := dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr); err == nil {
		t.Fatalf("dial to a wrong WS path must fail")
	}
}

// The ws chain must reject a bad path/host at construction, before
// any dial happens.
func TestWSLinkRejectsBadOptions(t *testing.T) {
	serverAddr := M.Socksaddr{Addr: netip.MustParseAddr("127.0.0.1"), Port: 18080}
	for _, transport := range []*TransportOptions{
		{Type: "ws", WSPath: "ws"},
		{Type: "wss", WSHost: "cdn.example.com/ws"},
	} {
		if _, err := buildChain(context.Background(), logger.NOP(), testDialer{}, serverAddr, transport); err == nil {
			t.Fatalf("buildChain(%+v) must fail", transport)
		}
	}
}

// wss must build a TLS config (same common/tls stack as 2b) and
// complete a TLS+WS upgrade against a TLS test server with a
// self-signed cert (insecure=true, as the GUI exposes for
// self-signed front certs).
func TestWSSLinkEndToEnd(t *testing.T) {
	rec := &wsEchoRecord{}
	// httptest.NewUnstartedServer + StartTLS generates a cert for
	// 127.0.0.1.
	tlsSrv := httptest.NewUnstartedServer(wsEchoHandler(t, "/", rec))
	tlsSrv.StartTLS()
	defer tlsSrv.Close()

	serverAddr := testServerAddr(t, tlsSrv.URL)
	transport := &TransportOptions{Type: "wss", WSPath: "/", Insecure: true}
	dialer, err := buildChain(context.Background(), logger.NOP(), testDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(wss) failed: %v", err)
	}
	conn, err := dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr)
	if err != nil {
		t.Fatalf("wss dial failed: %v", err)
	}
	defer conn.Close()
	if _, err := conn.Write([]byte("hello")); err != nil {
		t.Fatalf("wss write failed: %v", err)
	}
	conn.SetReadDeadline(time.Now().Add(5 * time.Second))
	buf := make([]byte, 64)
	n, err := conn.Read(buf)
	if err != nil || string(buf[:n]) != "world" {
		t.Fatalf("wss read = %q, %v — want the binary echo \"world\"", buf[:n], err)
	}
	time.Sleep(300 * time.Millisecond)
	if rec.gotType != websocket.MessageBinary {
		t.Fatalf("wss server saw message type %v, want binary", rec.gotType)
	}
	if string(rec.gotMsg) != "hello" {
		t.Fatalf("wss server saw message %q, want hello", rec.gotMsg)
	}
}

// wss against a plain-TCP (non-TLS) server must fail with a TLS
// error — proving the link really wraps the dial in TLS instead
// of sending a plain WS upgrade.
func TestWSSLinkRequiresTLS(t *testing.T) {
	srv := httptest.NewServer(wsEchoHandler(t, "/", &wsEchoRecord{}))
	defer srv.Close()
	transport := &TransportOptions{Type: "wss", WSPath: "/", Insecure: true}
	serverAddr := testServerAddr(t, srv.URL)
	dialer, err := buildChain(context.Background(), logger.NOP(), testDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(wss) failed: %v", err)
	}
	_, err = dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr)
	if err == nil {
		t.Fatalf("wss dial to a plain-HTTP server must fail")
	}
}
