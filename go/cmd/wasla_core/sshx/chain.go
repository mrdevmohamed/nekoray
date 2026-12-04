package sshx

import (
	"context"

	"github.com/sagernet/sing-box/common/tls"
	"github.com/sagernet/sing-box/log"
	E "github.com/sagernet/sing/common/exceptions"
	M "github.com/sagernet/sing/common/metadata"
	N "github.com/sagernet/sing/common/network"
)

// Transport chain (design §2).
//
// The SSH handshake runs over whatever net.Conn the chain produces:
// base dialer (DialerOptions: direct TCP, or detour) -> [TLS wrap] ->
// [WS upgrade] -> [raw payload write] -> ssh.NewClientConn.
//
// A chainLink wraps one hop around a base dialer and returns the
// wrapped dialer. Links apply in slice order: the first link wraps
// the base dialer, the next wraps the result, and so on, so the
// dial order is base -> link[0] -> link[1] -> ... -> SSH.
//
// FOLLOW-UP CONTRACT for the Phase 2d agent: to add a hop,
// write one function of this exact shape and append it to the links
// slice in buildChain — do NOT restructure the outbound or the
// connect() path:
//
//	func myLink(ctx context.Context, logger log.ContextLogger,
//	    serverAddr M.Socksaddr, transport *TransportOptions) chainLink
//
// The link receives the transport object, so it can read its own
// fields (payload template, ws_path/ws_host/ws_headers, ...). The
// returned dialer must implement N.Dialer; for links that need a
// per-connection step (e.g. writing a payload after TCP connect),
// wrap the dialer so DialContext does the extra step and returns
// the resulting net.Conn. Chain order is fixed: TLS first, then WS,
// then payload (2e is tls+payload = TLS link + payload link).
type chainLink func(ctx context.Context, base N.Dialer) (N.Dialer, error)

// applyChain wraps base with each link in order.
func applyChain(ctx context.Context, base N.Dialer, links []chainLink) (N.Dialer, error) {
	dialer := base
	for _, link := range links {
		var err error
		dialer, err = link(ctx, dialer)
		if err != nil {
			return nil, err
		}
	}
	return dialer, nil
}

// buildChain validates the transport object and builds the dialer
// chain for it. With no transport (or type direct) it returns the
// base dialer unchanged — stock sing-box ssh behavior.
func buildChain(ctx context.Context, logger log.ContextLogger, base N.Dialer, serverAddr M.Socksaddr, transport *TransportOptions) (N.Dialer, error) {
	if err := validateTransport(transport); err != nil {
		return nil, err
	}
	var links []chainLink
	switch resolvedType(transport) {
	case TransportDirect:
		// No links: plain TCP, exactly like stock ssh.
	case TransportTLS:
		links = append(links, tlsLink(logger, serverAddr, transport))
	case TransportPayload:
		// Phase 2c: raw payload write after TCP connect to the
		// front proxy (payload.go). No TLS/WS link in this mode —
		// tls+payload (2e) composes TLS + payload.
		links = append(links, payloadLink(ctx, logger, serverAddr, transport))
	case TransportTLSPayload:
		// Phase 2e: composition of 2b + 2c, no new dialer code.
		// Chain order is fixed (TLS first, then WS, then
		// payload): the TLS link wraps the base dialer, the
		// payload link wraps the TLS dialer, so the payload is
		// written INSIDE the TLS stream to the HTTP proxy
		// behind the terminator. Server side: a TLS terminator
		// first, then the payload is read inside the decrypted
		// stream by the proxy. No sshd changes.
		links = append(links, tlsLink(logger, serverAddr, transport))
		links = append(links, payloadLink(ctx, logger, serverAddr, transport))
	case TransportWS, TransportWSS:
		// Phase 2d: WS upgrade (plain ws, or wss = WS over TLS)
		// to the front WS endpoint (websocket.go). The WS client
		// itself does the TLS wrap for wss — there is no separate
		// TLS link in this mode. Chain order stays fixed (TLS
		// first, then WS, then payload); 2e is tls+payload = TLS
		// link + payload link.
		if err := validateWSOptions(transport); err != nil {
			return nil, err
		}
		links = append(links, wsLink(ctx, logger, serverAddr, transport))
	}
	return applyChain(ctx, base, links)
}

// tlsLink (Phase 2b) wraps the base dialer in a TLS client using
// common/tls (the same stack trojan/vless use): the SSH handshake
// then runs inside the TLS stream. SNI defaults to the front host.
//
// Honesty note (design §7): uTLS disguises the outer ClientHello
// only — this hides the SNI/host, not the fact that SSH runs inside
// the tunnel. The GUI states this plainly; do not promise more.
func tlsLink(logger log.ContextLogger, serverAddr M.Socksaddr, transport *TransportOptions) chainLink {
	return func(ctx context.Context, base N.Dialer) (N.Dialer, error) {
		sni := resolveSNI(transport, serverAddr.Addr.String())
		tlsOptions := buildTLSOptions(transport, serverAddr.Addr.String())
		tlsConfig, err := tls.NewClientWithOptions(tls.ClientOptions{
			Context:       ctx,
			Logger:        logger,
			ServerAddress: sni,
			Options:       tlsOptions,
		})
		if err != nil {
			return nil, E.Cause(err, "create ssh tls client")
		}
		if tlsConfig == nil {
			return nil, E.New("tls transport enabled but no tls config was built")
		}
		return tls.NewDialer(base, tlsConfig), nil
	}
}
