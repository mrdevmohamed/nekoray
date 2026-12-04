// Chain-composition tests (SSH Phase 2e, design §3.4).
//
// 2e adds no new dialer code: tls+payload composes the 2b TLS link
// and the 2c payload link, in that order — TLS first, payload
// inside the TLS stream. These tests pin that order at the
// dialer level (the outermost dialer must be the payload dialer
// wrapping the TLS dialer), not just at the source level.
package sshx

import (
	"context"
	"net"
	"testing"

	"github.com/sagernet/sing-box/common/tls"
	"github.com/sagernet/sing-box/log"
	M "github.com/sagernet/sing/common/metadata"
)

// stubDialer is a no-op base dialer: chain-construction tests only
// check what buildChain wraps around it, never an actual dial.
type stubDialer struct{}

func (stubDialer) DialContext(ctx context.Context, network string, destination M.Socksaddr) (net.Conn, error) {
	return nil, nil
}

func (stubDialer) ListenPacket(ctx context.Context, destination M.Socksaddr) (net.PacketConn, error) {
	return nil, nil
}

func TestBuildChainTLSPayloadOrder(t *testing.T) {
	ctx := context.Background()
	serverAddr := M.ParseSocksaddr("127.0.0.1:18443")
	transport := &TransportOptions{
		Type:    TransportTLSPayload,
		SNI:     "localhost",
		Payload: "CONNECT [host_port] HTTP/1.1[crlf]Host: [host_port][crlf][crlf]",
	}
	dialer, err := buildChain(ctx, log.StdLogger(), stubDialer{}, serverAddr, transport)
	if err != nil {
		t.Fatalf("buildChain(tls+payload) must succeed: %v", err)
	}
	if dialer == nil {
		t.Fatalf("buildChain(tls+payload) must return a dialer")
	}
	// The outermost link is the payload dialer: it dials through
	// its base (the TLS dialer), then writes the payload into the
	// resulting TLS stream. If the order were reversed, the outer
	// dialer would be a TLS dialer and the payload would go out
	// in plaintext before the handshake.
	payload, ok := dialer.(*payloadDialer)
	if !ok {
		t.Fatalf("tls+payload chain outer dialer = %T, want *payloadDialer (payload link last)", dialer)
	}
	if _, ok := payload.base.(tls.Dialer); !ok {
		t.Fatalf("tls+payload chain inner dialer = %T, want a tls.Dialer (TLS link first)", payload.base)
	}
	// The payload dialer must carry the transport through, so the
	// template and the response check apply inside the TLS stream.
	if payload.transport != transport {
		t.Fatalf("payload dialer must carry the tls+payload transport object")
	}
}

func TestBuildChainTLSPayloadRequiresPayload(t *testing.T) {
	// An empty payload template is a configuration error at dial
	// time (payloadLink itself never fails construction — the
	// template is validated when the first connection is made —
	// so buildChain still succeeds here; the GUI refuses to emit
	// an empty payload, see Bean2CoreObj_box.cpp).
	ctx := context.Background()
	serverAddr := M.ParseSocksaddr("127.0.0.1:18443")
	if _, err := buildChain(ctx, log.StdLogger(), stubDialer{}, serverAddr, &TransportOptions{Type: TransportTLSPayload}); err != nil {
		t.Fatalf("buildChain(tls+payload) with empty payload must still construct: %v", err)
	}
}

func TestBuildChainSingleLinksUnchanged(t *testing.T) {
	// The single-link modes must keep their old shape after 2e:
	// tls is a bare TLS dialer, payload is a bare payload dialer.
	ctx := context.Background()
	serverAddr := M.ParseSocksaddr("127.0.0.1:18443")

	tlsDialer, err := buildChain(ctx, log.StdLogger(), stubDialer{}, serverAddr, &TransportOptions{Type: TransportTLS, SNI: "localhost"})
	if err != nil {
		t.Fatalf("buildChain(tls) must succeed: %v", err)
	}
	if _, ok := tlsDialer.(tls.Dialer); !ok {
		t.Fatalf("tls chain dialer = %T, want a tls.Dialer", tlsDialer)
	}

	payload, err := buildChain(ctx, log.StdLogger(), stubDialer{}, serverAddr, &TransportOptions{
		Type:    TransportPayload,
		Payload: "CONNECT [host_port] HTTP/1.1[crlf]Host: [host_port][crlf][crlf]",
	})
	if err != nil {
		t.Fatalf("buildChain(payload) must succeed: %v", err)
	}
	if _, ok := payload.(*payloadDialer); !ok {
		t.Fatalf("payload chain dialer = %T, want *payloadDialer", payload)
	}
}
