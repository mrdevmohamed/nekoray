// Custom payload dialer (SSH Phase 2c, design §3.2).
//
// Chain link: after TCP connect to the front proxy, write the
// payload template with substitutions, optionally validate the
// proxy's HTTP response, then discard everything up to the SSH
// banner (seekSSHBanner — a double-GET payload's first response
// body would otherwise overflow x/crypto's 255-byte version
// reader), and hand the socket to ssh.NewClientConn.
//
// The payload is just bytes — the same link also serves the
// "WS via payload" variant (the template is a WS upgrade request).
//
// Presets (verbatim from design §7 — do NOT "fix", normalize, or
// add headers; header case differs between templates on purpose):
//
//	WS upgrade (Jana's provider):
//	  GET / HTTP/1.1[crlf]Host: [host][crlf]Connection: Upgrade[crlf]User-Agent: [ua][crlf]Upgrade: websocket[crlf][crlf]
//	vpnhck HTTP (port 80):
//	  GET wss://de1.vpnhck.site/ HTTP/1.1[crlf]Host: de1.vpnhck.site[crlf]Upgrade: Websocket[crlf]Connection: Keep-Alive[crlf][crlf]
//	vpnhck TLS (WSS ports):
//	  GET / HTTP/1.1[crlf]Host: de1.vpnhck.site[crlf]Upgrade: websocket[crlf][crlf]
//	fastssh WS (ports 80/2086):
//	  GET / HTTP/1.1[crlf]Host: uk.sshws.net[crlf]Upgrade: websocket[crlf][crlf]
//
// Substitutions (all resolved against the REAL sshd address, not
// the front proxy — see resolveSSHHost/resolveSSHPort):
//
//	[host], [ssh_host]  sshd host
//	[port], [ssh_port]  sshd port
//	[host_port], [ssh]  sshd host:port
//	[protocol]          "HTTP/1.1"
//	[ua]                default User-Agent string
//	[crlf]              "\r\n"
//	[lf]                "\n"
//	[raw], [real_raw]   "CONNECT host:port HTTP/1.0\r\n\r\n"
//	[netData], [realData] "CONNECT host:port HTTP/1.0"
//	[method]            "CONNECT"
//	[random]            a fresh hex nonce per connection
//
// Unknown [placeholders] are left untouched, so a future
// placeholder never silently becomes empty bytes.
package sshx

import (
	"bufio"
	"bytes"
	"context"
	"crypto/rand"
	"encoding/hex"
	"io"
	"net"
	"strconv"
	"strings"
	"time"

	"github.com/sagernet/sing-box/log"
	E "github.com/sagernet/sing/common/exceptions"
	M "github.com/sagernet/sing/common/metadata"
	N "github.com/sagernet/sing/common/network"
)

// defaultUserAgent is the [ua] substitution: a plain desktop Chrome
// string. The payload template is user-editable, so anyone who needs
// a different UA writes it in the template directly.
const defaultUserAgent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"

// payloadIOTimeout bounds the payload write + response read. The
// SSH connect() path applies its own TCP timeout afterwards; this
// one only covers the pre-SSH exchange with the front proxy.
const payloadIOTimeout = 10 * time.Second

// maxPayloadResponse is the largest proxy response header block the
// validation reads (8 KiB — far above any status line + headers).
const maxPayloadResponse = 8 * 1024

// maxBannerSeekBytes caps how much front-proxy output the banner
// seek discards before giving up (1 MiB). Together with the
// payloadIOTimeout deadline this bounds a stream that never sends
// an SSH banner — it cannot hang or consume memory forever.
const maxBannerSeekBytes = 1 << 20

// bannerConn replays bytes already read from the underlying conn
// (the SSH banner line plus anything buffered past it) before
// reading from the conn itself. All other methods delegate to the
// embedded conn, so deadlines and Close behave exactly as on the
// raw conn.
type bannerConn struct {
	net.Conn
	prefix []byte
	off    int
}

func (c *bannerConn) Read(b []byte) (int, error) {
	if c.off < len(c.prefix) {
		n := copy(b, c.prefix[c.off:])
		c.off += n
		return n, nil
	}
	return c.Conn.Read(b)
}

// seekSSHBanner discards everything the front proxy sends up to the
// SSH banner and returns a conn that replays the banner line (plus
// any bytes already buffered past it) for ssh.NewClientConn.
//
// Why this exists (2026-12-04, live failure on profile vpnhck-ws):
// a double-GET payload gets TWO responses — the first GET's
// response carries an HTML body. x/crypto's readVersion reads
// byte-at-a-time and overflows ("ssh: overflow reading version
// string") once more than 255 bytes precede the SSH banner, so a
// single long body line — or long headers in total — kills the
// handshake before the banner is ever seen. Flipping
// check_response on does NOT help: the validator only consumes the
// first response's headers, the body still poisons the stream.
// The seek reads lines with NO 255-byte cap and discards them until
// one starts with "SSH-", so any number of pipelined responses and
// bodies is harmless.
//
// Runs under the caller's payloadIOTimeout deadline (set by
// payloadDialer.DialContext); the byte cap is the second guard.
func seekSSHBanner(conn net.Conn) (net.Conn, error) {
	reader := bufio.NewReader(conn)
	total := 0
	for {
		line, err := reader.ReadBytes('\n')
		total += len(line)
		if bytes.HasPrefix(line, []byte("SSH-")) {
			// Replay the banner line plus anything the buffered
			// reader already pulled past it (e.g. the first SSH
			// binary packet bytes arriving in the same segment).
			prefix := append([]byte(nil), line...)
			if n := reader.Buffered(); n > 0 {
				rest := make([]byte, n)
				if _, rerr := io.ReadFull(reader, rest); rerr != nil {
					return nil, E.Cause(rerr, "ssh payload: read buffered bytes after SSH banner")
				}
				prefix = append(prefix, rest...)
			}
			return &bannerConn{Conn: conn, prefix: prefix}, nil
		}
		if total > maxBannerSeekBytes {
			return nil, E.New("ssh payload: no SSH banner within ", maxBannerSeekBytes, " bytes of front-proxy output (check the payload template and the front proxy)")
		}
		if err != nil {
			if err == io.EOF {
				return nil, E.New("ssh payload: front proxy closed the connection before sending an SSH banner (check the payload template and the front proxy)")
			}
			return nil, E.Cause(err, "ssh payload: read front-proxy output while seeking SSH banner")
		}
	}
}

// expandPayload substitutes the template placeholders for one
// connection. [random] gets a fresh nonce on every call; every other
// placeholder is deterministic for the same sshd address.
func expandPayload(template, sshHost string, sshPort uint16) string {
	hostPort := net.JoinHostPort(sshHost, strconv.Itoa(int(sshPort)))
	nonce := make([]byte, 8)
	if _, err := rand.Read(nonce); err != nil {
		// crypto/rand failing is effectively impossible; fall back
		// to a zero nonce rather than failing the connection.
		nonce = make([]byte, 8)
	}
	random := hex.EncodeToString(nonce)
	// strings.NewReplacer does a single pass: replacement values are
	// never re-scanned, so a [crlf] inside a replacement (e.g. the
	// [raw] value) stays literal bytes. Longer placeholders first,
	// so [host_port] wins over [host] and [real_raw] over [raw].
	return strings.NewReplacer(
		"[host_port]", hostPort,
		"[ssh_host]", sshHost,
		"[ssh_port]", strconv.Itoa(int(sshPort)),
		"[real_raw]", "CONNECT "+hostPort+" HTTP/1.0\r\n\r\n",
		"[realData]", "CONNECT "+hostPort+" HTTP/1.0",
		"[netData]", "CONNECT "+hostPort+" HTTP/1.0",
		"[protocol]", "HTTP/1.1",
		"[host]", sshHost,
		"[port]", strconv.Itoa(int(sshPort)),
		"[ssh]", hostPort,
		"[method]", "CONNECT",
		"[random]", random,
		"[crlf]", "\r\n",
		"[lf]", "\n",
		"[raw]", "CONNECT "+hostPort+" HTTP/1.0\r\n\r\n",
		"[ua]", defaultUserAgent,
	).Replace(template)
}

// validatePayloadResponse reads the front proxy's response until the
// header terminator (\r\n\r\n) and validates the status line BEFORE
// the SSH handshake starts: without this, a proxy 407/403 surfaces
// as a cryptic SSH handshake failure. Accepts 200 (CONNECT/proxy
// OK) and 101 (WebSocket upgrade OK — the WS-upgrade presets expect
// 101); anything else is an error naming the status code.
//
// The read is byte-at-a-time on the raw conn, so it can never
// over-read into the SSH banner the server sends next — those bytes
// stay in the socket for ssh.NewClientConn.
func validatePayloadResponse(conn net.Conn) error {
	var buf strings.Builder
	one := make([]byte, 1)
	for buf.Len() < maxPayloadResponse {
		n, err := conn.Read(one)
		if n > 0 {
			buf.WriteByte(one[0])
			if strings.HasSuffix(buf.String(), "\r\n\r\n") {
				return validatePayloadStatusLine(buf.String())
			}
		}
		if err != nil {
			if err == io.EOF {
				return E.New("ssh payload: proxy closed the connection without a response (check the payload template and the front proxy)")
			}
			return E.Cause(err, "ssh payload: read proxy response")
		}
	}
	return E.New("ssh payload: proxy response exceeded ", maxPayloadResponse, " bytes without a header terminator")
}

// validatePayloadStatusLine checks the first line of a response
// header block: it must be "HTTP/x.y <code> ..." with code 200 or
// 101, otherwise the error names the status code and line.
func validatePayloadStatusLine(headers string) error {
	firstLine := strings.SplitN(headers, "\r\n", 2)[0]
	fields := strings.Fields(firstLine)
	if len(fields) < 2 || !strings.HasPrefix(fields[0], "HTTP/") {
		return E.New("ssh payload: proxy response is not HTTP: ", strconv.Quote(firstLine), " (disable the response check if the front sends no HTTP response)")
	}
	code, err := strconv.Atoi(fields[1])
	if err != nil {
		return E.New("ssh payload: proxy response has an unreadable status code: ", strconv.Quote(firstLine))
	}
	if code == 200 || code == 101 {
		return nil
	}
	return E.New("ssh payload: proxy rejected the request with HTTP status ", code, " (", firstLine, ")")
}

// payloadLink (Phase 2c) is the chain link that writes the payload
// template after TCP connect. It follows the chain contract in
// chain.go exactly: one function of this shape, appended to the
// links slice in buildChain.
func payloadLink(ctx context.Context, logger log.ContextLogger, serverAddr M.Socksaddr, transport *TransportOptions) chainLink {
	return func(ctx context.Context, base N.Dialer) (N.Dialer, error) {
		return &payloadDialer{
			base:       base,
			serverAddr: serverAddr,
			transport:  transport,
		}, nil
	}
}

// payloadDialer wraps a base dialer: DialContext dials the front
// (server/server_port), writes the expanded payload, optionally
// validates the proxy response, and returns the resulting conn for
// the SSH handshake. ListenPacket is not meaningful for SSH — it
// just delegates to the base dialer.
type payloadDialer struct {
	base       N.Dialer
	serverAddr M.Socksaddr
	transport  *TransportOptions
}

func (d *payloadDialer) DialContext(ctx context.Context, network string, destination M.Socksaddr) (net.Conn, error) {
	conn, err := d.base.DialContext(ctx, network, destination)
	if err != nil {
		return nil, err
	}
	// Bound the pre-SSH exchange; the SSH connect() path applies
	// its own timeout after we return.
	if err := conn.SetDeadline(time.Now().Add(payloadIOTimeout)); err != nil {
		conn.Close()
		return nil, E.Cause(err, "ssh payload: set io deadline")
	}
	defer conn.SetDeadline(time.Time{})
	payload := expandPayload(d.transport.Payload, resolveSSHHost(d.transport, d.serverAddr.Addr.String()), resolveSSHPort(d.transport))
	if _, err := io.WriteString(conn, payload); err != nil {
		conn.Close()
		return nil, E.Cause(err, "ssh payload: write payload to front proxy")
	}
	if responseCheckEnabled(d.transport) {
		if err := validatePayloadResponse(conn); err != nil {
			conn.Close()
			return nil, err
		}
	}
	// Discard everything up to the SSH banner (first response's
	// body, any further pipelined responses) — see seekSSHBanner.
	// Without this, x/crypto's readVersion overflows on any
	// pre-banner output over 255 bytes total, e.g. the HTML body
	// of a double-GET payload's first response.
	bannerConn, err := seekSSHBanner(conn)
	if err != nil {
		conn.Close()
		return nil, err
	}
	return bannerConn, nil
}

func (d *payloadDialer) ListenPacket(ctx context.Context, destination M.Socksaddr) (net.PacketConn, error) {
	return d.base.ListenPacket(ctx, destination)
}
