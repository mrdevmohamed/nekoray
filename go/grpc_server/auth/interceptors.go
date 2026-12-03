package auth

import (
	"context"

	"google.golang.org/grpc"
)

// UnaryServerInterceptor returns a unary server interceptor that authenticates
// each call with authFunc (replaces go-grpc-middleware/auth, whose v1.3.0 no
// longer resolves against current grpc versions).
func UnaryServerInterceptor(authFunc func(ctx context.Context) (context.Context, error)) grpc.UnaryServerInterceptor {
	return func(ctx context.Context, req any, info *grpc.UnaryServerInfo, handler grpc.UnaryHandler) (any, error) {
		newCtx, err := authFunc(ctx)
		if err != nil {
			return nil, err
		}
		return handler(newCtx, req)
	}
}

// StreamServerInterceptor returns a stream server interceptor that
// authenticates each stream with authFunc.
func StreamServerInterceptor(authFunc func(ctx context.Context) (context.Context, error)) grpc.StreamServerInterceptor {
	return func(srv any, ss grpc.ServerStream, info *grpc.StreamServerInfo, handler grpc.StreamHandler) error {
		newCtx, err := authFunc(ss.Context())
		if err != nil {
			return err
		}
		wrapped := &wrappedServerStream{ServerStream: ss, ctx: newCtx}
		return handler(srv, wrapped)
	}
}

type wrappedServerStream struct {
	grpc.ServerStream
	ctx context.Context
}

func (w *wrappedServerStream) Context() context.Context {
	return w.ctx
}
