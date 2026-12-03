package grpc_server

import (
	"context"
	"crypto/tls"
	"errors"
	"fmt"
	"net"
	"net/http"
	"net/http/httptrace"
	"time"
)

// Latency measurement, reimplemented from the old libneko speedtest package
// (same semantics, no libneko dependency).

// UrlTest measures round-trip latency of link through client with two GET
// requests and returns the second request's time from handshake-end to first
// response byte, in milliseconds. Equivalent to the old
// speedtest.UrlTest(client, link, timeout, speedtest.UrlTestStandard_RTT).
func UrlTest(client *http.Client, link string, timeout int32) (int32, error) {
	if client == nil {
		return 0, fmt.Errorf("no client")
	}
	defer client.CloseIdleConnections()

	errNoRedir := errors.New("no redir")
	client.CheckRedirect = func(req *http.Request, via []*http.Request) error {
		return errNoRedir
	}

	ctx, cancel := context.WithTimeout(context.Background(), time.Duration(timeout)*time.Millisecond)
	defer cancel()

	req, err := http.NewRequestWithContext(ctx, "GET", link, nil)
	if err != nil {
		return 0, err
	}

	var hskEnd time.Time
	var timeEnd time.Time

	trace := &httptrace.ClientTrace{
		TLSHandshakeDone: func(cs tls.ConnectionState, err error) {
			hskEnd = time.Now()
		},
		GotFirstResponseByte: func() {
			timeEnd = time.Now()
		},
		WroteHeaders: func() {
			hskEnd = time.Now()
		},
	}
	req = req.WithContext(httptrace.WithClientTrace(req.Context(), trace))

	// Two requests: the first warms the connection, the second is measured.
	for i := 0; i < 2; i++ {
		resp, err := client.Do(req)
		if err != nil {
			if errors.Is(err, errNoRedir) {
				err = nil
			} else {
				return 0, err
			}
		}
		if resp != nil {
			resp.Body.Close()
		}
	}

	if timeEnd.IsZero() {
		timeEnd = time.Now()
	}

	return int32(timeEnd.Sub(hskEnd).Milliseconds()), nil
}

// TcpPing dials address over TCP and returns the connect time in milliseconds.
// Equivalent to the old speedtest.TcpPing.
func TcpPing(address string, timeout int32) (ms int32, err error) {
	startTime := time.Now()
	c, err := net.DialTimeout("tcp", address, time.Duration(timeout)*time.Millisecond)
	endTime := time.Now()
	if err == nil {
		ms = int32(endTime.Sub(startTime).Milliseconds())
		c.Close()
	}
	return
}
