package main

import (
	"fmt"
	"os"
	_ "unsafe"

	"grpc_server"

	"github.com/matsuridayo/libneko/neko_common"
	boxmain "github.com/sagernet/sing-box/cmd/sing-box"
	"github.com/sagernet/sing-box/constant"
)

func main() {
	fmt.Println("sing-box:", constant.Version, "Wasla:", neko_common.Version_neko)
	fmt.Println()

	// wasla_core
	if len(os.Args) > 1 && os.Args[1] == "wasla" {
		neko_common.RunMode = neko_common.RunMode_NekoBox_Core // libneko enum name (Phase 3)
		grpc_server.RunCore(setupCore, &server{})
		return
	}

	// sing-box
	boxmain.Main()
}
