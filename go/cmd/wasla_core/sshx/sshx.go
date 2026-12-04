// Package sshx is Wasla's custom `ssh` outbound (SSH Phase 2b).
//
// It is a near-copy of stock sing-box 1.14.7 `protocol/ssh` (see
// outbound.go for the line-by-line deviation list), with one change:
// the TCP dial step becomes a pluggable transport chain
// (see chain.go): base dialer -> [TLS wrap] -> [WS upgrade] ->
// [raw payload write] -> ssh.NewClientConn.
//
// Phase 2b builds the shell + registry swap + the TLS link;
// Phase 2c adds the payload link (payload.go). The WS link is a
// later phase (2d) that plugs into the same chain: a new link is
// one chainLink added in buildChain, no restructuring of the SSH
// client logic.
//
// When `transport` is absent (or type `direct`), the outbound behaves
// exactly like stock sing-box ssh, so Phase 1 (Direct SSH) profiles
// keep working byte-for-byte.
package sshx

import (
	"github.com/sagernet/sing-box/adapter/outbound"
	C "github.com/sagernet/sing-box/constant"
)

// RegisterOutbound registers this package's outbound as type `ssh`,
// replacing the stock sing-box ssh registration. outbound.Registry
// overwrites by type name, so calling this after
// include.OutboundRegistry() (which registers the stock one) swaps
// the type: option parsing and construction both go through sshx.
func RegisterOutbound(registry *outbound.Registry) {
	outbound.Register[Options](registry, C.TypeSSH, NewOutbound)
}
