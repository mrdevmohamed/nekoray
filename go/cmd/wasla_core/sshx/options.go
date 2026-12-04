package sshx

import (
	"github.com/sagernet/sing-box/option"
	E "github.com/sagernet/sing/common/exceptions"
	"github.com/sagernet/sing/common/json/badoption"
)

// Options is stock option.SSHOutboundOptions plus one new `transport`
// object (design §2). When Transport is nil, the outbound behaves
// exactly like stock sing-box ssh.
type Options struct {
	option.SSHOutboundOptions
	Transport *TransportOptions `json:"transport,omitempty"`
}

// Transport type names (design §2). Only `direct` and `tls` are
// implemented in Phase 2b; the rest are later phases (2c payload,
// 2d ws/wss, 2e tls+payload) and are rejected with a clear
// "not yet implemented" error rather than silently falling back
// to direct.
const (
	TransportDirect     = "direct"
	TransportTLS        = "tls"
	TransportHTTP       = "http"
	TransportPayload    = "payload"
	TransportWS         = "ws"
	TransportWSS        = "wss"
	TransportTLSPayload = "tls+payload"
)

// TransportOptions is the `transport` object of the ssh outbound.
// `server` / `server_port` in the outbound JSON always mean the front
// endpoint we TCP-dial; the real sshd address is the same endpoint in
// direct and TLS modes (the TLS terminator forwards to sshd), so no
// separate ssh_host/ssh_port is needed in this phase.
type TransportOptions struct {
	// Type selects the chain: direct | tls (2b). http, payload,
	// ws, wss, tls+payload are later phases.
	Type string `json:"type,omitempty"`
	// Front endpoint for http/tls/ws modes (the thing we TCP-dial).
	// Unused in 2b: server/server_port already name the front.
	ProxyServer string `json:"proxy_server,omitempty"`
	ProxyPort   uint16 `json:"proxy_port,omitempty"`
	// TLS SNI (defaults to the front host when empty).
	SNI string `json:"sni,omitempty"`
	// TLS ALPN list (single string or list, like stock TLS options).
	ALPN badoption.Listable[string] `json:"alpn,omitempty"`
	// Skip TLS certificate verification (self-signed front certs).
	Insecure bool `json:"insecure,omitempty"`
	// uTLS ClientHello fingerprint, e.g. "chrome" (same preset list
	// the GUI's VLESS/Trojan editor uses). Empty = Go stdlib TLS.
	UTLSFingerprint string `json:"utls_fingerprint,omitempty"`
	// Raw payload template (Phase 2c). Parsed but unused in 2b.
	Payload string `json:"payload,omitempty"`
	// WebSocket endpoint (Phase 2d). Parsed but unused in 2b.
	WSPath    string            `json:"ws_path,omitempty"`
	WSHost    string            `json:"ws_host,omitempty"`
	WSHeaders map[string]string `json:"ws_headers,omitempty"`
}

// resolvedType returns the effective transport type: empty or
// absent transport means direct (stock behavior).
func resolvedType(transport *TransportOptions) string {
	if transport == nil || transport.Type == "" {
		return TransportDirect
	}
	return transport.Type
}

// validateTransport rejects unknown transport types with a clear
// error (never a silent fall-back to direct) and reports the
// later-phase types as not yet implemented.
func validateTransport(transport *TransportOptions) error {
	switch resolvedType(transport) {
	case TransportDirect, TransportTLS:
		return nil
	case TransportHTTP, TransportPayload, TransportWS, TransportWSS, TransportTLSPayload:
		return E.New("ssh transport type ", transport.Type, " is not implemented yet (Phase 2b implements direct and tls only)")
	default:
		return E.New("unknown ssh transport type: ", transport.Type)
	}
}

// resolveSNI returns the SNI for the TLS handshake: the configured
// value, or the front host (the server address) when not given.
func resolveSNI(transport *TransportOptions, serverHost string) string {
	if transport != nil && transport.SNI != "" {
		return transport.SNI
	}
	return serverHost
}

// buildTLSOptions converts the transport's TLS settings into the
// stock option.OutboundTLSOptions the common/tls stack consumes.
func buildTLSOptions(transport *TransportOptions, serverHost string) option.OutboundTLSOptions {
	tlsOptions := option.OutboundTLSOptions{
		Enabled:    true,
		ServerName: resolveSNI(transport, serverHost),
		Insecure:   transport.Insecure,
		ALPN:       transport.ALPN,
	}
	if transport.UTLSFingerprint != "" {
		tlsOptions.UTLS = &option.OutboundUTLSOptions{
			Enabled:     true,
			Fingerprint: transport.UTLSFingerprint,
		}
	}
	return tlsOptions
}
