# ws-ssh-bridge — reference WebSocket→TCP bridge for Wasla SSH (Phase 2d)

Plain `sshd` cannot speak WebSocket. This tiny server sits in front of
it: it upgrades `GET <path>` to WebSocket and pipes **binary** frames
to `sshd` (and back). Deploy it on the same host as your SSH server
(or anywhere that can reach it), point a Wasla `ws`/`wss` SSH profile
at it, and the SSH handshake runs inside the WebSocket stream.

## Build

Standalone — it is **not** built as part of `wasla_core` or the GUI
build. From this directory:

```sh
go build -o ws-ssh-bridge .
```

Needs Go 1.26+ and `github.com/coder/websocket` v1.8.14 (the same
library sing-box's WebSocket client is built on, so the two sides
agree on framing; it is already in Wasla's module cache).

## Run

```sh
./ws-ssh-bridge --listen :8080 --path / --ssh 127.0.0.1:22
```

| Flag | Default | Meaning |
| ---- | ------- | ------- |
| `--listen` | `:8080` | Address to listen on (`host:port`) |
| `--path` | `/` | WebSocket path to serve — any other path gets a plain 404 |
| `--ssh` | `127.0.0.1:22` | sshd address to forward streams to (`host:port`) |
| `--tls-cert` / `--tls-key` | — | Serve WSS directly (both required together) |

For WSS you can either pass `--tls-cert`/`--tls-key` (the bridge
serves TLS itself) or put the bridge behind a TLS terminator
(stunnel, nginx, HAProxy) that forwards plaintext to it.

## Point a Wasla profile at it

In the SSH profile editor, choose transport **WebSocket** (or
**WebSocket (TLS)** for WSS) and set:

- **Address / Port** — the bridge's address (the front WS endpoint),
  e.g. `203.0.113.10`, port `8080` (or `443` for WSS).
- **Path** — the same `--path` value (default `/`).
- **Host header** — defaults to the front host; set it only if your
  front expects a different `Host` (e.g. a CDN hostname).
- **SSH server / port** — the real sshd, if it is not on the same
  host as the bridge (defaults: front host / port 22).
- For WSS: **SNI** (defaults to the front host), **Allow insecure**
  for a self-signed front certificate, ALPN, uTLS fingerprint.

Or share it as a link (design §5):

```
ssh://user:password@203.0.113.10:8080?transport=ws&path=/&host=203.0.113.10#My SSH via WS
ssh://user:password@203.0.113.10:443?transport=wss&path=/&sni=203.0.113.10#My SSH via WSS
```

Private keys are never in links — re-add the key in the editor.

## Cloudflare Tunnel alternative

If you do not want to run this bridge, Cloudflare Tunnel
(`cloudflared`) can do the same job: point a `cloudflared` tunnel at
your sshd (TCP) and expose it on a hostname whose Cloudflare proxy
speaks WebSocket — Wasla's `wss` transport then connects through
Cloudflare's edge. Note Cloudflare closes idle WebSocket connections
after ~100s, so SSH keepalives matter on long-idle sessions.

## Notes

- Binary frames only: the bridge closes the connection on a text
  frame (the Wasla WS client always sends binary).
- The bridge logs each accept/close and any dial/read error in
  plain text to stderr — check its log first if a profile fails to
  connect.
- The bridge does no authentication itself: anyone who can reach it
  can attempt an SSH login. Put it behind a firewall / TLS client
  authentication, or on a private network, and rely on sshd's own
  auth (password / key) as the gate.
