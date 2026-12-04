package main

// Minimal sing-box CLI for wasla_core.
//
// The old binary fell through to the full sing-box CLI (boxmain.Main) when
// its first argument was not "wasla". That entry point died with boxmain.
// Only two subcommands are kept, covering the only in-repo caller — the root
// VPN script (res/vpn/vpn-run-root.sh runs: ./wasla_core run -c <config>):
//
//	wasla_core run -c <config.json>    start the core from a config file
//	wasla_core check -c <config.json>  validate a config file and exit
//
// Anything else the old full CLI offered (format, geoip, rule-set, ...)
// is intentionally not reimplemented here.

import (
	"context"
	"flag"
	"fmt"
	"os"
	"os/signal"
	"syscall"
)

func parseConfigFlag(args []string) (string, error) {
	fs := flag.NewFlagSet("wasla_core", flag.ContinueOnError)
	fs.SetOutput(os.Stderr)
	configPath := fs.String("c", "", "config file path")
	fs.StringVar(configPath, "config", "", "config file path")
	if err := fs.Parse(args); err != nil {
		return "", err
	}
	if *configPath == "" {
		return "", fmt.Errorf("missing required -c <config.json>")
	}
	return *configPath, nil
}

func readConfigFile(path string) ([]byte, error) {
	content, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("read config at %s: %w", path, err)
	}
	return content, nil
}

// runCLI starts a core instance from a config file and blocks until it is
// interrupted (SIGINT/SIGTERM/SIGHUP). Returns a process exit code.
func runCLI(args []string) int {
	configPath, err := parseConfigFlag(args)
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		return 2
	}
	content, err := readConfigFile(configPath)
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		return 1
	}
	inst, cancel, _, _, err := createBox(content, nil)
	if err != nil {
		fmt.Fprintln(os.Stderr, "create service:", err)
		return 1
	}
	fmt.Fprintln(os.Stderr, "sing-box started")

	signals := make(chan os.Signal, 1)
	signal.Notify(signals, os.Interrupt, syscall.SIGTERM, syscall.SIGHUP)
	<-signals
	cancel()
	if err := inst.Close(); err != nil {
		fmt.Fprintln(os.Stderr, "close service:", err)
		return 1
	}
	return 0
}

// checkCLI validates a config file (parse + box.New) and exits 0 when valid.
func checkCLI(args []string) int {
	configPath, err := parseConfigFlag(args)
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		return 2
	}
	content, err := readConfigFile(configPath)
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		return 1
	}
	options, err := parseConfig(content)
	if err != nil {
		fmt.Fprintln(os.Stderr, "decode config:", err)
		return 1
	}
	ctx, cancel := context.WithCancel(coreContext())
	defer cancel()
	inst, err := newBoxForCheck(ctx, options)
	if err != nil {
		fmt.Fprintln(os.Stderr, "invalid config:", err)
		return 1
	}
	_ = inst.Close()
	fmt.Println("configuration is valid")
	return 0
}
