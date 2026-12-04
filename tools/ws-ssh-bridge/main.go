// ws-ssh-bridge is the reference WebSocket→TCP bridge for Wasla
// SSH Phase 2d (design §3.5): plain sshd cannot speak WebSocket,
// so this tiny server sits in front of it — it upgrades
// GET <path> to WebSocket and pipes BINARY frames to sshd.
//
// Build (standalone — NOT part of the wasla_core or GUI build):
//
//	go build -o ws-ssh-bridge .
//
// Run:
//
//	./ws-ssh-bridge --listen :8080 --path / --ssh 127.0.0.1:22
//
// For WSS, either put it behind stunnel / a TLS terminator, or
// pass --tls-cert/--tls-key:
//
//	./ws-ssh-bridge --listen :8443 --tls-cert fullchain.pem --tls-key privkey.pem
//
// The bridge uses github.com/coder/websocket (v1.8.14) — the same
// library sing-box's v2raywebsocket client is built on, so the
// two sides agree on framing. Binary frames only: a text frame
// from either side is a protocol error and closes the connection
// (the Wasla WS client always sends binary).
package main

import (
	"context"
	"flag"
	"io"
	"log"
	"net"
	"net/http"
	"sync"

	"github.com/coder/websocket"
)

func main() {
	listen := flag.String("listen", ":8080", "address to listen on (host:port)")
	path := flag.String("path", "/", "WebSocket path to serve (requests to any other path get 404)")
	sshTarget := flag.String("ssh", "127.0.0.1:22", "sshd address to forward WebSocket streams to (host:port)")
	tlsCert := flag.String("tls-cert", "", "TLS certificate file (enables WSS; requires --tls-key)")
	tlsKey := flag.String("tls-key", "", "TLS private key file (enables WSS; requires --tls-cert)")
	flag.Parse()
	if (*tlsCert == "") != (*tlsKey == "") {
		log.Fatal("--tls-cert and --tls-key must be given together")
	}

	mux := http.NewServeMux()
	mux.HandleFunc(*path, func(w http.ResponseWriter, r *http.Request) {
		// ServeMux routes by pattern, so an exact path match is
		// already enforced here — but check anyway: a pattern of
		// "/" matches every path, and the wrong-path case must be
		// a plain 404, never an upgrade attempt.
		if r.URL.Path != *path {
			http.NotFound(w, r)
			return
		}
		// The WS client is Wasla, not a browser: there is no
		// Origin to check, so skip the origin check.
		ws, err := websocket.Accept(w, r, &websocket.AcceptOptions{
			InsecureSkipVerify: true,
		})
		if err != nil {
			log.Printf("accept from %s: %v", r.RemoteAddr, err)
			return
		}
		log.Printf("accepted ws from %s -> ssh %s", r.RemoteAddr, *sshTarget)
		handleConn(r.Context(), ws, *sshTarget)
	})

	scheme := "ws"
	if *tlsCert != "" {
		scheme = "wss"
	}
	log.Printf("ws-ssh-bridge listening on %s (%s://%s%s) -> ssh %s", *listen, scheme, *listen, *path, *sshTarget)
	var err error
	if *tlsCert != "" {
		err = http.ListenAndServeTLS(*listen, *tlsCert, *tlsKey, mux)
	} else {
		err = http.ListenAndServe(*listen, mux)
	}
	log.Fatal(err)
}

// handleConn dials sshd and pipes one WebSocket connection to it
// until either side closes: ws -> ssh forwards each BINARY message
// as bytes (a text message is a protocol error and closes the
// connection), ssh -> ws forwards each TCP read as one BINARY
// message.
func handleConn(ctx context.Context, ws *websocket.Conn, sshTarget string) {
	ssh, err := net.Dial("tcp", sshTarget)
	if err != nil {
		log.Printf("dial ssh %s: %v", sshTarget, err)
		ws.Close(websocket.StatusInternalError, "cannot reach sshd")
		return
	}
	defer ssh.Close()

	ctx, cancel := context.WithCancel(ctx)
	defer cancel()

	var wg sync.WaitGroup
	wg.Add(2)
	// WebSocket -> sshd.
	go func() {
		defer wg.Done()
		defer cancel()
		for {
			msgType, msg, err := ws.Read(ctx)
			if err != nil {
				if ctx.Err() == nil {
					log.Printf("ws read: %v", err)
				}
				return
			}
			if msgType != websocket.MessageBinary {
				log.Printf("ws: got text frame, closing (binary frames only)")
				ws.Close(websocket.StatusUnsupportedData, "binary frames only")
				return
			}
			if _, err := ssh.Write(msg); err != nil {
				log.Printf("ssh write: %v", err)
				return
			}
		}
	}()
	// sshd -> WebSocket.
	go func() {
		defer wg.Done()
		defer cancel()
		buf := make([]byte, 32*1024)
		for {
			n, err := ssh.Read(buf)
			if n > 0 {
				if werr := ws.Write(ctx, websocket.MessageBinary, buf[:n]); werr != nil {
					if ctx.Err() == nil {
						log.Printf("ws write: %v", werr)
					}
					return
				}
			}
			if err != nil {
				if err != io.EOF {
					log.Printf("ssh read: %v", err)
				}
				ws.Close(websocket.StatusNormalClosure, "")
				return
			}
		}
	}()
	wg.Wait()
	log.Printf("closed ws <-> ssh %s", sshTarget)
}
