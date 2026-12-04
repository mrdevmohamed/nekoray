// WebSocket dialer (SSH Phase 2d, design §3.5).
//
// Chain link: upgrade the TCP connection to the front WS endpoint
// to a WebSocket stream (plain `ws`, or `wss` = WS over TLS using
// the same common/tls stack as the 2b TLS link), then hand the
// stream to ssh.NewClientConn.
//
// The link reuses sing-box's own reusable WS client —
// transport/v2raywebsocket.NewClient(ctx, dialer, serverAddr,
// V2RayWebsocketOptions{Path, Headers}, tlsConfig) — whose
// DialContext() net.Conn IS the WS stream. It is a generic WS/WSS
// dialer, not tied to VMess: it adds Sec-WebSocket-Key/Version
// automatically, and sends the configured Host header (the GUI's
// ws_host, default = front host) as the HTTP Host. MaxEarlyData is
// NOT needed for SSH and is left unset.
//
// Addressing (same model as 2c): the base dialer dials
// server/server_port — the FRONT WS endpoint. The real sshd is
// ssh_host/ssh_port in the transport object (defaults = front host
// / 22); the SSH host-verification name is the real sshd host,
// which outbound.go already resolves via resolveSSHHost.
//
// Server side (plain sshd CANNOT speak WS): a WS→TCP bridge in
// front of sshd — the reference bridge in tools/ws-ssh-bridge/,
// or Cloudflare Tunnel as the documented alternative. The bridge
// must use BINARY frames — the v2raywebsocket client does.
package sshx

import (
	"context"
	"net"
	"os"
	"strings"

	"github.com/sagernet/sing-box/adapter"
	"github.com/sagernet/sing-box/common/tls"
	"github.com/sagernet/sing-box/log"
	"github.com/sagernet/sing-box/option"
	"github.com/sagernet/sing-box/transport/v2raywebsocket"
	E "github.com/sagernet/sing/common/exceptions"
	"github.com/sagernet/sing/common/json/badoption"
	M "github.com/sagernet/sing/common/metadata"
	N "github.com/sagernet/sing/common/network"
)

// buildWSOptions converts the transport's WS settings into the
// option.V2RayWebsocketOptions the sing-box WS client consumes.
// The path defaults to "/" when empty; the Host header defaults
// to the front host. An explicit Host entry inside ws_headers wins
// over the default.
func buildWSOptions(transport *TransportOptions, serverHost string) option.V2RayWebsocketOptions {
	path := ""
	if transport != nil {
		path = transport.WSPath
	}
	if path == "" {
		path = "/"
	}
	host := ""
	if transport != nil {
		host = transport.WSHost
	}
	if host == "" {
		host = serverHost
	}
	headers := badoption.HTTPHeader{
		"Host": badoption.Listable[string]{host},
	}
	if transport != nil {
		for name, value := range transport.WSHeaders {
			headers[name] = badoption.Listable[string]{value}
		}
	}
	return option.V2RayWebsocketOptions{
		Path:    path,
		Headers: headers,
	}
}

// validateWSOptions rejects a WS configuration the client cannot
// send: a path that does not start with "/" (the client prefixes
// one, so "ws" would silently become "/ws" — fail loudly instead
// of guessing), and a Host header that is not a bare host
// (no "/", whitespace, or scheme — it goes on the request line's
// Host header verbatim).
func validateWSOptions(transport *TransportOptions) error {
	if transport == nil {
		return nil
	}
	if transport.WSPath != "" && !strings.HasPrefix(transport.WSPath, "/") {
		return E.New("ssh websocket: ws_path must start with \"/\", got ", transport.WSPath)
	}
	if transport.WSHost != "" && (strings.ContainsAny(transport.WSHost, "/ \t\r\n") || strings.Contains(transport.WSHost, "://")) {
		return E.New("ssh websocket: ws_host must be a bare host, got ", transport.WSHost)
	}
	return nil
}

// wsLink (Phase 2d) is the chain link that upgrades the TCP
// connection to the front WS endpoint. It follows the chain
// contract in chain.go exactly: one function of this shape,
// appended to the links slice in buildChain. For `wss` the TLS
// config is built with the same common/tls stack 2b uses (SNI
// defaults to the front host, insecure/ALPN/uTLS from the
// transport object); for plain `ws` the TLS config is nil.
func wsLink(ctx context.Context, logger log.ContextLogger, serverAddr M.Socksaddr, transport *TransportOptions) chainLink {
	return func(ctx context.Context, base N.Dialer) (N.Dialer, error) {
		var tlsConfig tls.Config
		if resolvedType(transport) == TransportWSS {
			var err error
			tlsConfig, err = tls.NewClientWithOptions(tls.ClientOptions{
				Context:       ctx,
				Logger:        logger,
				ServerAddress: resolveSNI(transport, serverAddr.Addr.String()),
				Options:       buildTLSOptions(transport, serverAddr.Addr.String()),
			})
			if err != nil {
				return nil, E.Cause(err, "create ssh wss tls client")
			}
			if tlsConfig == nil {
				return nil, E.New("wss transport enabled but no tls config was built")
			}
		}
		client, err := v2raywebsocket.NewClient(ctx, base, serverAddr, buildWSOptions(transport, serverAddr.Addr.String()), tlsConfig)
		if err != nil {
			return nil, E.Cause(err, "create ssh websocket client")
		}
		return &wsDialer{client: client}, nil
	}
}

// wsDialer wraps a sing-box WS client as an N.Dialer: DialContext
// performs the WS upgrade and returns the WS stream. The
// destination argument is ignored — the client always dials the
// front WS endpoint it was built with (serverAddr). ListenPacket
// is not meaningful for SSH — the outbound itself rejects UDP.
type wsDialer struct {
	client adapter.V2RayClientTransport
}

func (d *wsDialer) DialContext(ctx context.Context, network string, destination M.Socksaddr) (net.Conn, error) {
	return d.client.DialContext(ctx)
}

func (d *wsDialer) ListenPacket(ctx context.Context, destination M.Socksaddr) (net.PacketConn, error) {
	return nil, os.ErrInvalid
}
