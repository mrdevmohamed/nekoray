package main

import (
	"context"
	"errors"
	"fmt"

	"grpc_server"
	"grpc_server/gen"

	box "github.com/sagernet/sing-box"
	"github.com/sagernet/sing-box/experimental/v2rayapi"

	"log"
)

type server struct {
	grpc_server.BaseServer
}

func (s *server) Start(ctx context.Context, in *gen.LoadConfigReq) (out *gen.ErrorResp, _ error) {
	var err error

	defer func() {
		out = &gen.ErrorResp{}
		if err != nil {
			out.Error = err.Error()
			instance = nil
			instanceCancel = nil
			instanceStats = nil
		}
	}()

	if grpc_server.Debug {
		log.Println("Start:", in.CoreConfig)
	}

	if instance != nil {
		err = errors.New("instance already started")
		return
	}

	var statsOutbounds []string
	if in.StatsOutbounds != nil {
		statsOutbounds = in.StatsOutbounds
	}

	instance, instanceCancel, instanceStats, err = createBox([]byte(in.CoreConfig), statsOutbounds)

	return
}

func (s *server) Stop(ctx context.Context, in *gen.EmptyReq) (out *gen.ErrorResp, _ error) {
	var err error

	defer func() {
		out = &gen.ErrorResp{}
		if err != nil {
			out.Error = err.Error()
		}
	}()

	if instance == nil {
		return
	}

	instanceCancel()
	err = instance.Close()

	instance = nil
	instanceCancel = nil
	instanceStats = nil

	return
}

func (s *server) Test(ctx context.Context, in *gen.TestReq) (out *gen.TestResp, _ error) {
	var err error
	out = &gen.TestResp{Ms: 0}

	defer func() {
		if err != nil {
			out.Error = err.Error()
		}
	}()

	if in.Mode == gen.TestMode_UrlTest {
		var i *box.Box
		var cancel context.CancelFunc
		if in.Config != nil {
			// Test instance (no traffic stats attached).
			i, cancel, _, err = createBox([]byte(in.Config.CoreConfig), nil)
			if i != nil {
				defer i.Close()
				defer cancel()
			}
			if err != nil {
				return
			}
		} else {
			// Test running instance
			i = instance
			if i == nil {
				return
			}
		}
		// Latency (measured through the proxy, same RTT semantics as before).
		var ms int32
		ms, err = grpc_server.UrlTest(grpc_server.CreateProxyHttpClient(i), in.Url, in.Timeout)
		out.Ms = ms
	} else if in.Mode == gen.TestMode_TcpPing {
		var ms int32
		ms, err = grpc_server.TcpPing(in.Address, in.Timeout)
		out.Ms = ms
	} else if in.Mode == gen.TestMode_FullTest {
		i, cancel, _, err := createBox([]byte(in.Config.CoreConfig), nil)
		if i != nil {
			defer i.Close()
			defer cancel()
		}
		if err != nil {
			return
		}
		return grpc_server.DoFullTest(ctx, in, i)
	}

	return
}

func (s *server) QueryStats(ctx context.Context, in *gen.QueryStatsReq) (out *gen.QueryStatsResp, _ error) {
	out = &gen.QueryStatsResp{}

	if instance != nil && instanceStats != nil {
		name := fmt.Sprintf("outbound>>>%s>>>traffic>>>%s", in.Tag, in.Direct)
		resp, err := instanceStats.QueryStats(ctx, &v2rayapi.QueryStatsRequest{
			Patterns: []string{name},
		})
		if err == nil {
			for _, stat := range resp.Stat {
				if stat.Name == name {
					out.Traffic = stat.Value
					break
				}
			}
		}
	}

	return
}

func (s *server) ListConnections(ctx context.Context, in *gen.EmptyReq) (*gen.ListConnectionsResp, error) {
	out := &gen.ListConnectionsResp{
		// TODO upstream api
	}
	return out, nil
}
