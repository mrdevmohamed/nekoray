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

// Transport type names (design §2). `direct`, `tls`, `payload`,
// `ws`, `wss` and `tls+payload` are implemented (Phases 2b, 2c, 2d,
// 2e); `http` stays a GUI-side detour (Phase 2a) and is rejected
// here with a clear "not yet implemented" error rather than
// silently falling back to direct.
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
//
// Phase 2c (payload) is the exception, and 2e (tls+payload)
// inherits it: the front is an HTTP proxy behind a TLS
// terminator and the sshd is a different host/port, so the
// payload template needs the real sshd address for substitution
// ([host]/[port]/[host_port]) and the SSH handshake needs it as
// the host-verification name. SSHHost defaults to the front host
// and SSHPort to 22 when left empty.
type TransportOptions struct {
	// Type selects the chain: direct | tls (2b) | payload (2c) |
	// ws | wss (2d) | tls+payload (2e: TLS wrap, then the payload
	// write inside the TLS stream). http is a GUI-side detour
	// (2a), not a chain type.
	Type string `json:"type,omitempty"`
	// Front endpoint for http/tls/ws modes (the thing we TCP-dial).
	// Unused in 2b: server/server_port already name the front.
	ProxyServer string `json:"proxy_server,omitempty"`
	ProxyPort   uint16 `json:"proxy_port,omitempty"`
	// Real sshd address (Phase 2c payload). Empty SSHHost means the
	// front host; zero SSHPort means 22.
	SSHHost string `json:"ssh_host,omitempty"`
	SSHPort uint16 `json:"ssh_port,omitempty"`
	// Validate the proxy's HTTP response before starting SSH
	// (Phase 2c). Nil (absent) means true: accept 200/101, reject
	// anything else with an error naming the status code. Set
	// false for front servers that send no response at all (the
	// tunnel just opens) — otherwise the check would wait for a
	// response that never comes.
	CheckResponse *bool `json:"check_response,omitempty"`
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
	// WebSocket endpoint (Phase 2d). WSPath defaults to "/" and
	// WSHost to the front host when empty; WSHeaders are extra
	// headers sent on the upgrade request.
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
// error (never a silent fall-back to direct) and reports `http`
// as not implemented in the chain — it is a GUI-side detour
// (Phase 2a), not a chain link. Every other type in the const
// block is accepted (2e completes the list with tls+payload).
func validateTransport(transport *TransportOptions) error {
	switch resolvedType(transport) {
	case TransportDirect, TransportTLS, TransportPayload, TransportWS, TransportWSS, TransportTLSPayload:
		return nil
	case TransportHTTP:
		return E.New("ssh transport type ", transport.Type, " is not implemented yet (http is a GUI-side detour in Phase 2a, not a chain link; the chain implements direct, tls, payload, ws, wss and tls+payload)")
	default:
		return E.New("unknown ssh transport type: ", transport.Type)
	}
}

// resolveSSHHost returns the real sshd host: the configured
// ssh_host, or the front host when not given (front == sshd for
// the provider presets, where the proxy and sshd share a host).
func resolveSSHHost(transport *TransportOptions, serverHost string) string {
	if transport != nil && transport.SSHHost != "" {
		return transport.SSHHost
	}
	return serverHost
}

// resolveSSHPort returns the real sshd port: the configured
// ssh_port, or 22 when not given.
func resolveSSHPort(transport *TransportOptions) uint16 {
	if transport != nil && transport.SSHPort != 0 {
		return transport.SSHPort
	}
	return 22
}

// responseCheckEnabled reports whether the payload response check
// runs: on unless explicitly disabled (nil/absent means on).
func responseCheckEnabled(transport *TransportOptions) bool {
	if transport == nil || transport.CheckResponse == nil {
		return true
	}
	return *transport.CheckResponse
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
