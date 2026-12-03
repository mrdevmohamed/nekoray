package main

import (
	"fmt"
	"os"

	"grpc_server"

	"github.com/sagernet/sing-box/constant"
)

func main() {
	fmt.Println("sing-box:", constant.Version, "Wasla:", grpc_server.VersionWasla)
	fmt.Println()

	if len(os.Args) > 1 {
		switch os.Args[1] {
		case "wasla":
			// wasla_core: the desktop GUI drives the core over gRPC.
			grpc_server.RunCore(setupCore, &server{})
			return
		case "run":
			// Minimal sing-box CLI, used by the root VPN script
			// (res/vpn/vpn-run-root.sh runs: ./wasla_core run -c <config>).
			os.Exit(runCLI(os.Args[2:]))
			return
		case "check":
			os.Exit(checkCLI(os.Args[2:]))
			return
		}
	}

	fmt.Fprintln(os.Stderr, "usage: wasla_core wasla | run -c <config.json> | check -c <config.json>")
	os.Exit(2)
}
