package sshx

import (
	"context"
	"net"
	"net/netip"
	"strings"
	"sync"
	"testing"
	"time"

	M "github.com/sagernet/sing/common/metadata"
	N "github.com/sagernet/sing/common/network"
)

// testDialer is a minimal N.Dialer that dials plain TCP: enough to
// exercise a chain link end to end without a sing-box router.
type testDialer struct{ net.Dialer }

func (d testDialer) DialContext(ctx context.Context, network string, destination M.Socksaddr) (net.Conn, error) {
	return d.Dialer.DialContext(ctx, network, destination.String())
}

func (d testDialer) ListenPacket(ctx context.Context, destination M.Socksaddr) (net.PacketConn, error) {
	return nil, nil
}

func TestExpandPayloadPlaceholders(t *testing.T) {
	got := expandPayload(
		"CONNECT [host_port] HTTP/1.1[crlf]Host: [host][crlf]X-Port: [port][crlf]X-SSH: [ssh_host]:[ssh_port] / [ssh][crlf]X-M: [method][crlf]X-P: [protocol][crlf]X-UA: [ua][crlf]X-LF: [lf]end",
		"sshd.example.com", 2222)
	if !strings.Contains(got, "CONNECT sshd.example.com:2222 HTTP/1.1\r\n") {
		t.Fatalf("CONNECT line wrong: %q", got)
	}
	if !strings.Contains(got, "Host: sshd.example.com\r\n") {
		t.Fatalf("[host] wrong: %q", got)
	}
	if !strings.Contains(got, "X-Port: 2222\r\n") {
		t.Fatalf("[port] wrong: %q", got)
	}
	if !strings.Contains(got, "X-SSH: sshd.example.com:2222 / sshd.example.com:2222\r\n") {
		t.Fatalf("[ssh_host]/[ssh_port]/[ssh] wrong: %q", got)
	}
	if !strings.Contains(got, "X-M: CONNECT\r\n") {
		t.Fatalf("[method] wrong: %q", got)
	}
	if !strings.Contains(got, "X-P: HTTP/1.1\r\n") {
		t.Fatalf("[protocol] wrong: %q", got)
	}
	if !strings.Contains(got, "X-UA: "+defaultUserAgent+"\r\n") {
		t.Fatalf("[ua] wrong: %q", got)
	}
	if !strings.Contains(got, "X-LF: \nend") {
		t.Fatalf("[lf] wrong: %q", got)
	}
	// [crlf] must be real CRLF bytes, not the literal text.
	if strings.Contains(got, "[crlf]") || strings.Contains(got, "[host") {
		t.Fatalf("unexpanded placeholder left: %q", got)
	}
}

func TestExpandPayloadRawAndNetData(t *testing.T) {
	got := expandPayload("[raw]", "10.0.0.5", 22)
	if want := "CONNECT 10.0.0.5:22 HTTP/1.0\r\n\r\n"; got != want {
		t.Fatalf("[raw] = %q, want %q", got, want)
	}
	if got := expandPayload("[real_raw]", "10.0.0.5", 22); got != "CONNECT 10.0.0.5:22 HTTP/1.0\r\n\r\n" {
		t.Fatalf("[real_raw] = %q", got)
	}
	if got := expandPayload("[netData]", "10.0.0.5", 22); got != "CONNECT 10.0.0.5:22 HTTP/1.0" {
		t.Fatalf("[netData] = %q", got)
	}
	if got := expandPayload("[realData]", "10.0.0.5", 22); got != "CONNECT 10.0.0.5:22 HTTP/1.0" {
		t.Fatalf("[realData] = %q", got)
	}
	// Unknown placeholders are left untouched, never blanked.
	if got := expandPayload("X: [unknown] Y", "h", 22); got != "X: [unknown] Y" {
		t.Fatalf("unknown placeholder = %q, want it untouched", got)
	}
}

func TestExpandPayloadRandomIsFresh(t *testing.T) {
	a := expandPayload("[random]", "h", 22)
	b := expandPayload("[random]", "h", 22)
	if a == b || a == "[random]" || len(a) != 16 {
		t.Fatalf("[random] must be a fresh 16-hex nonce per call, got %q and %q", a, b)
	}
}

// The provider presets from design §7, verbatim: the template
// engine must expand them exactly — no added headers, no header
// case normalization, no absolute-form rewriting.
func TestExpandPayloadProviderPresets(t *testing.T) {
	// Preset #1 (Jana's WS-upgrade payload), [host]/[ua]/[crlf].
	got := expandPayload("GET / HTTP/1.1[crlf]Host: [host][crlf]Connection: Upgrade[crlf]User-Agent: [ua][crlf]Upgrade: websocket[crlf][crlf]", "de1.vpnhck.site", 22)
	want := "GET / HTTP/1.1\r\nHost: de1.vpnhck.site\r\nConnection: Upgrade\r\nUser-Agent: " + defaultUserAgent + "\r\nUpgrade: websocket\r\n\r\n"
	if got != want {
		t.Fatalf("preset #1 = %q, want %q", got, want)
	}

	// Preset #2 vpnhck HTTP: absolute-form request line and
	// "Websocket" capital-S — kept verbatim.
	got = expandPayload("GET wss://de1.vpnhck.site/ HTTP/1.1[crlf]Host: de1.vpnhck.site[crlf]Upgrade: Websocket[crlf]Connection: Keep-Alive[crlf][crlf]", "de1.vpnhck.site", 22)
	want = "GET wss://de1.vpnhck.site/ HTTP/1.1\r\nHost: de1.vpnhck.site\r\nUpgrade: Websocket\r\nConnection: Keep-Alive\r\n\r\n"
	if got != want {
		t.Fatalf("vpnhck HTTP preset = %q, want %q", got, want)
	}

	// Preset #2 vpnhck TLS: lowercase "websocket".
	got = expandPayload("GET / HTTP/1.1[crlf]Host: de1.vpnhck.site[crlf]Upgrade: websocket[crlf][crlf]", "de1.vpnhck.site", 22)
	want = "GET / HTTP/1.1\r\nHost: de1.vpnhck.site\r\nUpgrade: websocket\r\n\r\n"
	if got != want {
		t.Fatalf("vpnhck TLS preset = %q, want %q", got, want)
	}

	// Preset #3 fastssh: no Connection header — must stay absent.
	got = expandPayload("GET / HTTP/1.1[crlf]Host: uk.sshws.net[crlf]Upgrade: websocket[crlf][crlf]", "uk.sshws.net", 22)
	want = "GET / HTTP/1.1\r\nHost: uk.sshws.net\r\nUpgrade: websocket\r\n\r\n"
	if got != want {
		t.Fatalf("fastssh preset = %q, want %q", got, want)
	}

	// Generic CONNECT / GET / POST templates.
	got = expandPayload("CONNECT [host_port] HTTP/1.1[crlf]Host: [host_port][crlf][crlf]", "sshd.example.com", 2222)
	want = "CONNECT sshd.example.com:2222 HTTP/1.1\r\nHost: sshd.example.com:2222\r\n\r\n"
	if got != want {
		t.Fatalf("CONNECT template = %q, want %q", got, want)
	}
	got = expandPayload("GET http://[host_port]/ HTTP/1.1[crlf]Host: [host_port][crlf][crlf]", "sshd.example.com", 2222)
	want = "GET http://sshd.example.com:2222/ HTTP/1.1\r\nHost: sshd.example.com:2222\r\n\r\n"
	if got != want {
		t.Fatalf("GET template = %q, want %q", got, want)
	}
	got = expandPayload("POST http://[host_port]/ HTTP/1.1[crlf]Host: [host_port][crlf]Content-Length: 0[crlf][crlf]", "sshd.example.com", 2222)
	want = "POST http://sshd.example.com:2222/ HTTP/1.1\r\nHost: sshd.example.com:2222\r\nContent-Length: 0\r\n\r\n"
	if got != want {
		t.Fatalf("POST template = %q, want %q", got, want)
	}
}

func TestResolveSSHHostPort(t *testing.T) {
	if got := resolveSSHHost(nil, "front.example.com"); got != "front.example.com" {
		t.Fatalf("nil transport ssh host = %q, want front host", got)
	}
	if got := resolveSSHHost(&TransportOptions{}, "front.example.com"); got != "front.example.com" {
		t.Fatalf("empty ssh_host = %q, want front host", got)
	}
	if got := resolveSSHHost(&TransportOptions{SSHHost: "sshd.example.com"}, "front.example.com"); got != "sshd.example.com" {
		t.Fatalf("explicit ssh_host = %q, want sshd.example.com", got)
	}
	if got := resolveSSHPort(nil); got != 22 {
		t.Fatalf("nil transport ssh port = %d, want 22", got)
	}
	if got := resolveSSHPort(&TransportOptions{}); got != 22 {
		t.Fatalf("zero ssh_port = %d, want 22", got)
	}
	if got := resolveSSHPort(&TransportOptions{SSHPort: 2222}); got != 2222 {
		t.Fatalf("explicit ssh_port = %d, want 2222", got)
	}
}

func TestResponseCheckEnabled(t *testing.T) {
	if !responseCheckEnabled(nil) || !responseCheckEnabled(&TransportOptions{}) {
		t.Fatalf("response check must default to ON (nil/absent)")
	}
	on := true
	if !responseCheckEnabled(&TransportOptions{CheckResponse: &on}) {
		t.Fatalf("explicit check_response=true must be ON")
	}
	off := false
	if responseCheckEnabled(&TransportOptions{CheckResponse: &off}) {
		t.Fatalf("explicit check_response=false must be OFF")
	}
}

func TestValidatePayloadResponse(t *testing.T) {
	accept := []string{
		"HTTP/1.1 200 Connection Established\r\n\r\n",
		"HTTP/1.1 200 OK\r\nProxy-Connection: keep-alive\r\n\r\n",
		"HTTP/1.0 200 OK\r\n\r\n",
		"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\r\n",
	}
	for _, resp := range accept {
		server, client := net.Pipe()
		go func() {
			defer server.Close()
			_, _ = server.Write([]byte(resp))
			// Keep the pipe open briefly: the validator must stop
			// at \r\n\r\n and NOT wait for close.
			time.Sleep(200 * time.Millisecond)
		}()
		if err := validatePayloadResponse(client); err != nil {
			t.Fatalf("response %q must be accepted: %v", resp, err)
		}
		client.Close()
	}

	reject := []struct {
		resp string
		want string // substring the error must name
	}{
		{"HTTP/1.1 407 Proxy Authentication Required\r\nProxy-Authenticate: Basic\r\n\r\n", "407"},
		{"HTTP/1.1 403 Forbidden\r\n\r\n", "403"},
		{"HTTP/1.1 502 Bad Gateway\r\n\r\n", "502"},
		// Not HTTP at all, but terminated: the status-line check fires.
		{"SSH-2.0-OpenSSH_9.6\r\n\r\n", "not HTTP"},
		// No terminator and the proxy closes: EOF error, not a hang.
		{"garbage with no CRLF terminator", "closed the connection"},
		// No terminator and the proxy keeps talking: the 8 KiB cap fires.
		{strings.Repeat("A", 9000), "header terminator"},
	}
	for _, tc := range reject {
		server, client := net.Pipe()
		go func() {
			defer server.Close()
			_, _ = server.Write([]byte(tc.resp))
			// For the no-terminator case the validator reads until
			// EOF: close after writing so it terminates.
			if !strings.HasSuffix(tc.resp, "\r\n\r\n") {
				return
			}
			time.Sleep(200 * time.Millisecond)
		}()
		err := validatePayloadResponse(client)
		client.Close()
		if err == nil {
			t.Fatalf("response %q must be rejected", tc.resp)
		}
		if !strings.Contains(err.Error(), tc.want) {
			t.Fatalf("response %q error = %v, want it to name %q", tc.resp, err, tc.want)
		}
	}

	// EOF with no bytes at all: clear error, not a hang.
	server, client := net.Pipe()
	go server.Close()
	if err := validatePayloadResponse(client); err == nil || !strings.Contains(err.Error(), "closed the connection") {
		t.Fatalf("immediate EOF error = %v, want a closed-connection error", err)
	}
	client.Close()
}

// End to end through buildChain: the payload link dials the front,
// writes the expanded template, validates the 200, and returns a
// conn the SSH handshake could use — with no over-read past the
// header terminator (bytes the server sends after the headers must
// still be readable on the returned conn).
func TestPayloadLinkEndToEnd(t *testing.T) {
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatalf("listen: %v", err)
	}
	defer ln.Close()
	front := ln.Addr().(*net.TCPAddr)

	var mu sync.Mutex
	var gotPayload string
	go func() {
		conn, err := ln.Accept()
		if err != nil {
			return
		}
		defer conn.Close()
		buf := make([]byte, 4096)
		// Read until the payload's own \r\n\r\n.
		var acc strings.Builder
		for !strings.HasSuffix(acc.String(), "\r\n\r\n") {
			n, err := conn.Read(buf)
			if err != nil {
				return
			}
			acc.Write(buf[:n])
		}
		mu.Lock()
		gotPayload = acc.String()
		mu.Unlock()
		_, _ = conn.Write([]byte("HTTP/1.1 200 Connection Established\r\n\r\n"))
		// Bytes after the headers (e.g. an SSH banner) must survive
		// the validation read and be readable on the client conn.
		_, _ = conn.Write([]byte("SSH-2.0-OpenSSH_9.6\r\n"))
		time.Sleep(200 * time.Millisecond)
	}()

	transport := &TransportOptions{
		Type:    "payload",
		Payload: "CONNECT [host_port] HTTP/1.1[crlf]Host: [host_port][crlf][crlf]",
		SSHHost: "sshd.example.com",
		SSHPort: 2222,
	}
	serverAddr := M.Socksaddr{Addr: netip.MustParseAddr("127.0.0.1"), Port: uint16(front.Port)}
	dialer, err := buildChain(context.Background(), nil, testDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(payload) failed: %v", err)
	}
	conn, err := dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr)
	if err != nil {
		t.Fatalf("payload dial failed: %v", err)
	}
	defer conn.Close()
	mu.Lock()
	payload := gotPayload
	mu.Unlock()
	if want := "CONNECT sshd.example.com:2222 HTTP/1.1\r\nHost: sshd.example.com:2222\r\n\r\n"; payload != want {
		t.Fatalf("server saw payload %q, want %q", payload, want)
	}
	// The post-header bytes must still be there.
	conn.SetReadDeadline(time.Now().Add(2 * time.Second))
	buf := make([]byte, 64)
	n, err := conn.Read(buf)
	if err != nil || string(buf[:n]) != "SSH-2.0-OpenSSH_9.6\r\n" {
		t.Fatalf("post-header read = %q, %v — validation over-read past the headers", buf[:n], err)
	}
}

// seekSSHBanner: discard junk lines (including one far over
// x/crypto's 255-byte version limit) up to the banner, and replay
// the banner plus bytes buffered past it.
func TestSeekSSHBanner(t *testing.T) {
	server, client := net.Pipe()
	go func() {
		defer server.Close()
		// Pre-banner junk: short header lines, then one 400-byte
		// body line with no newline — the exact shape that made
		// x/crypto overflow in the live vpnhck-ws failure.
		_, _ = server.Write([]byte("HTTP/1.1 200 OK\r\nContent-Length: 400\r\n\r\n"))
		_, _ = server.Write([]byte(strings.Repeat("B", 400) + "\r\n"))
		_, _ = server.Write([]byte("HTTP/1.1 101 Switching Protocols\r\n\r\n"))
		_, _ = server.Write([]byte("SSH-2.0-OpenSSH_9.6\r\nAFTER-BANNER"))
		time.Sleep(200 * time.Millisecond)
	}()
	conn, err := seekSSHBanner(client)
	if err != nil {
		t.Fatalf("seekSSHBanner failed: %v", err)
	}
	defer conn.Close()
	buf := make([]byte, 64)
	conn.SetReadDeadline(time.Now().Add(2 * time.Second))
	n, err := conn.Read(buf)
	if err != nil || string(buf[:n]) != "SSH-2.0-OpenSSH_9.6\r\nAFTER-BANNER" {
		t.Fatalf("banner read = %q, %v — want the banner plus the bytes buffered past it", buf[:n], err)
	}
	client.Close()
}

// No banner before EOF: a clear error, not a hang.
func TestSeekSSHBannerEOFWithoutBanner(t *testing.T) {
	server, client := net.Pipe()
	go func() {
		_, _ = server.Write([]byte("HTTP/1.1 200 OK\r\n\r\nsome body, no banner\r\n"))
		server.Close()
	}()
	if _, err := seekSSHBanner(client); err == nil || !strings.Contains(err.Error(), "SSH banner") {
		t.Fatalf("EOF-without-banner error = %v, want it to name the SSH banner", err)
	}
	client.Close()
}

// End to end through buildChain with Jana's double-GET payload
// (first GET: bug host; second GET: WS upgrade), check_response
// both ON (default) and OFF (her live setting): the dial must
// succeed and the returned conn must start at the SSH banner —
// the 400-byte body line of the first response must never reach
// x/crypto's version reader.
func TestPayloadLinkDoubleResponseSeeksBanner(t *testing.T) {
	for _, checkOff := range []bool{false, true} {
		ln, err := net.Listen("tcp", "127.0.0.1:0")
		if err != nil {
			t.Fatalf("listen: %v", err)
		}
		front := ln.Addr().(*net.TCPAddr)
		go func() {
			conn, err := ln.Accept()
			if err != nil {
				return
			}
			defer conn.Close()
			defer ln.Close()
			buf := make([]byte, 4096)
			// Read the double payload (two \r\n\r\n terminators).
			var acc strings.Builder
			for strings.Count(acc.String(), "\r\n\r\n") < 2 {
				n, err := conn.Read(buf)
				if err != nil {
					return
				}
				acc.Write(buf[:n])
			}
			// First response: 200 with an HTML-ish body whose
			// single line is 400 bytes with no newline.
			_, _ = conn.Write([]byte("HTTP/1.1 200 OK\r\nContent-Length: 400\r\n\r\n"))
			_, _ = conn.Write([]byte(strings.Repeat("B", 400) + "\r\n"))
			// Second response: 101 upgrade, then the SSH banner
			// plus trailing bytes (to prove the replay buffer).
			_, _ = conn.Write([]byte("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n\r\n"))
			_, _ = conn.Write([]byte("SSH-2.0-OpenSSH_9.6\r\nAFTER-BANNER"))
			time.Sleep(200 * time.Millisecond)
		}()
		transport := &TransportOptions{
			Type:    "payload",
			Payload: "GET / HTTP/1.1[crlf]Host: m.presidency.eg[crlf]Connection: @voltagoo[crlf][crlf]GET / HTTP/1.1[crlf]Host: [host][crlf]Upgrade: Websocket[crlf][crlf]",
			SSHHost: "uk.sshws.net",
			SSHPort: 80,
		}
		if checkOff {
			off := false
			transport.CheckResponse = &off
		}
		serverAddr := M.Socksaddr{Addr: netip.MustParseAddr("127.0.0.1"), Port: uint16(front.Port)}
		dialer, err := buildChain(context.Background(), nil, testDialer{}, serverAddr, transport)
		if err != nil {
			t.Fatalf("checkOff=%v: buildChain(payload) failed: %v", checkOff, err)
		}
		conn, err := dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr)
		if err != nil {
			t.Fatalf("checkOff=%v: double-payload dial failed: %v", checkOff, err)
		}
		conn.SetReadDeadline(time.Now().Add(2 * time.Second))
		buf := make([]byte, 64)
		n, err := conn.Read(buf)
		conn.Close()
		if err != nil || string(buf[:n]) != "SSH-2.0-OpenSSH_9.6\r\nAFTER-BANNER" {
			t.Fatalf("checkOff=%v: banner read = %q, %v — want the banner plus trailing bytes", checkOff, buf[:n], err)
		}
	}
}

// A stream that never sends a banner must fail the dial cleanly
// (byte cap), not hang until the deadline.
func TestPayloadLinkNoBannerFails(t *testing.T) {
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatalf("listen: %v", err)
	}
	defer ln.Close()
	front := ln.Addr().(*net.TCPAddr)
	go func() {
		conn, err := ln.Accept()
		if err != nil {
			return
		}
		defer conn.Close()
		buf := make([]byte, 4096)
		// Read the payload first.
		var acc strings.Builder
		for !strings.HasSuffix(acc.String(), "\r\n\r\n") {
			n, err := conn.Read(buf)
			if err != nil {
				return
			}
			acc.Write(buf[:n])
		}
		// Then stream junk lines forever, never a banner.
		chunk := []byte(strings.Repeat("A", 65535) + "\n")
		for i := 0; i < 64; i++ {
			if _, err := conn.Write(chunk); err != nil {
				return
			}
		}
		time.Sleep(time.Second)
	}()
	off := false
	transport := &TransportOptions{
		Type:          "payload",
		Payload:       "GET / HTTP/1.1[crlf]Host: [host][crlf][crlf]",
		SSHHost:       "sshd.example.com",
		SSHPort:       22,
		CheckResponse: &off,
	}
	serverAddr := M.Socksaddr{Addr: netip.MustParseAddr("127.0.0.1"), Port: uint16(front.Port)}
	dialer, err := buildChain(context.Background(), nil, testDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(payload) failed: %v", err)
	}
	start := time.Now()
	_, err = dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr)
	if err == nil || !strings.Contains(err.Error(), "no SSH banner within") {
		t.Fatalf("no-banner dial error = %v, want the banner-cap error", err)
	}
	if elapsed := time.Since(start); elapsed > 5*time.Second {
		t.Fatalf("no-banner dial took %v — the byte cap should fail fast, well before the 10s deadline", elapsed)
	}
}

// A 407 from the front must fail the dial with an error naming 407
// (not a cryptic SSH handshake failure later).
func TestPayloadLinkRejects407(t *testing.T) {
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatalf("listen: %v", err)
	}
	defer ln.Close()
	front := ln.Addr().(*net.TCPAddr)
	go func() {
		conn, err := ln.Accept()
		if err != nil {
			return
		}
		defer conn.Close()
		buf := make([]byte, 4096)
		for {
			n, err := conn.Read(buf)
			if err != nil || strings.Contains(string(buf[:n]), "\r\n\r\n") {
				break
			}
		}
		_, _ = conn.Write([]byte("HTTP/1.1 407 Proxy Authentication Required\r\n\r\n"))
		time.Sleep(200 * time.Millisecond)
	}()
	transport := &TransportOptions{
		Type:    "payload",
		Payload: "CONNECT [host_port] HTTP/1.1[crlf][crlf]",
		SSHHost: "sshd.example.com",
		SSHPort: 2222,
	}
	serverAddr := M.Socksaddr{Addr: netip.MustParseAddr("127.0.0.1"), Port: uint16(front.Port)}
	dialer, err := buildChain(context.Background(), nil, testDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(payload) failed: %v", err)
	}
	_, err = dialer.DialContext(context.Background(), N.NetworkTCP, serverAddr)
	if err == nil || !strings.Contains(err.Error(), "407") {
		t.Fatalf("407 dial error = %v, want an error naming 407", err)
	}
}
