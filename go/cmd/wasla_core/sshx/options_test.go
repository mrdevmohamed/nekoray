package sshx

import (
	"testing"
)

func TestResolvedType(t *testing.T) {
	if got := resolvedType(nil); got != TransportDirect {
		t.Fatalf("nil transport = %q, want direct", got)
	}
	if got := resolvedType(&TransportOptions{}); got != TransportDirect {
		t.Fatalf("empty transport = %q, want direct", got)
	}
	if got := resolvedType(&TransportOptions{Type: "tls"}); got != TransportTLS {
		t.Fatalf("tls transport = %q, want tls", got)
	}
}

func TestValidateTransport(t *testing.T) {
	if err := validateTransport(nil); err != nil {
		t.Fatalf("nil transport must be valid (stock behavior): %v", err)
	}
	if err := validateTransport(&TransportOptions{Type: "direct"}); err != nil {
		t.Fatalf("direct must be valid: %v", err)
	}
	if err := validateTransport(&TransportOptions{Type: "tls"}); err != nil {
		t.Fatalf("tls must be valid: %v", err)
	}
	if err := validateTransport(&TransportOptions{Type: "payload"}); err != nil {
		t.Fatalf("payload must be valid (Phase 2c): %v", err)
	}
	if err := validateTransport(&TransportOptions{Type: "ws"}); err != nil {
		t.Fatalf("ws must be valid (Phase 2d): %v", err)
	}
	if err := validateTransport(&TransportOptions{Type: "wss"}); err != nil {
		t.Fatalf("wss must be valid (Phase 2d): %v", err)
	}
	if err := validateTransport(&TransportOptions{Type: "tls+payload"}); err != nil {
		t.Fatalf("tls+payload must be valid (Phase 2e: TLS link + payload link): %v", err)
	}
	// Unknown type: clear error, never a silent fall-back to direct.
	if err := validateTransport(&TransportOptions{Type: "bogus"}); err == nil {
		t.Fatalf("unknown transport type must error")
	}
	// http is a GUI-side detour (Phase 2a), not a chain link: it
	// is the only known type still rejected here.
	if err := validateTransport(&TransportOptions{Type: "http"}); err == nil {
		t.Fatalf("transport type %q must error as not implemented in the chain", "http")
	}
}

func TestResolveSNI(t *testing.T) {
	if got := resolveSNI(nil, "front.example.com"); got != "front.example.com" {
		t.Fatalf("nil transport SNI = %q, want front host", got)
	}
	if got := resolveSNI(&TransportOptions{}, "front.example.com"); got != "front.example.com" {
		t.Fatalf("empty SNI = %q, want front host", got)
	}
	if got := resolveSNI(&TransportOptions{SNI: "sni.example.com"}, "front.example.com"); got != "sni.example.com" {
		t.Fatalf("explicit SNI = %q, want sni.example.com", got)
	}
}

func TestBuildTLSOptions(t *testing.T) {
	opts := buildTLSOptions(&TransportOptions{
		SNI:             "sni.example.com",
		Insecure:        true,
		ALPN:            []string{"h2", "http/1.1"},
		UTLSFingerprint: "chrome",
	}, "front.example.com")
	if !opts.Enabled {
		t.Fatalf("tls options must be enabled")
	}
	if opts.ServerName != "sni.example.com" {
		t.Fatalf("ServerName = %q, want sni.example.com", opts.ServerName)
	}
	if !opts.Insecure {
		t.Fatalf("Insecure must pass through")
	}
	if len(opts.ALPN) != 2 || opts.ALPN[0] != "h2" {
		t.Fatalf("ALPN = %v, want [h2 http/1.1]", opts.ALPN)
	}
	if opts.UTLS == nil || !opts.UTLS.Enabled || opts.UTLS.Fingerprint != "chrome" {
		t.Fatalf("UTLS = %+v, want enabled chrome", opts.UTLS)
	}

	// Defaults: SNI falls back to the front host, no uTLS without a
	// fingerprint.
	def := buildTLSOptions(&TransportOptions{}, "front.example.com")
	if def.ServerName != "front.example.com" {
		t.Fatalf("default ServerName = %q, want front.example.com", def.ServerName)
	}
	if def.UTLS != nil {
		t.Fatalf("UTLS must be nil without a fingerprint, got %+v", def.UTLS)
	}
	if def.Insecure {
		t.Fatalf("Insecure must default to false")
	}
}
