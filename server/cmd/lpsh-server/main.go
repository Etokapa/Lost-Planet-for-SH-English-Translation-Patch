package main

import (
	"context"
	"encoding/base64"
	"log/slog"
	"net"
	"net/http"
	"os"
	"os/signal"
	"strconv"
	"strings"
	"syscall"
	"time"

	"lostplanetsh/server/internal/direct"
	"lostplanetsh/server/internal/service"
)

func main() {
	logger := slog.New(slog.NewJSONHandler(os.Stdout, nil))
	ctx := context.Background()
	var store service.Store
	if databaseURL := strings.TrimSpace(os.Getenv("DATABASE_URL")); databaseURL != "" {
		postgres, err := service.NewPostgresStore(ctx, databaseURL)
		if err != nil {
			logger.Error("postgres initialization failed", "error", err)
			os.Exit(1)
		}
		store = postgres
	} else {
		logger.Warn("DATABASE_URL is unset; rankings are in-memory")
		store = service.NewMemoryStore()
	}

	rawSecret := strings.TrimSpace(os.Getenv("LPSH_TICKET_SECRET"))
	secret := []byte(rawSecret)
	if encoded, found := strings.CutPrefix(rawSecret, "base64:"); found {
		decoded, err := base64.RawStdEncoding.DecodeString(encoded)
		if err != nil {
			logger.Error("LPSH_TICKET_SECRET has invalid base64")
			os.Exit(1)
		}
		secret = decoded
	}
	if rawSecret != "" && len(secret) < 32 {
		logger.Error("LPSH_TICKET_SECRET must contain at least 32 bytes")
		os.Exit(1)
	}
	app := service.New(store, service.Config{Secret: secret, Logger: logger})
	defer app.Close()

	address := strings.TrimSpace(os.Getenv("LPSH_LISTEN"))
	if address == "" {
		address = ":8080"
	}
	httpServer := &http.Server{
		Addr:              address,
		Handler:           app.Handler(),
		ReadHeaderTimeout: 5 * time.Second,
		ReadTimeout:       15 * time.Second,
		WriteTimeout:      35 * time.Second,
		IdleTimeout:       60 * time.Second,
		MaxHeaderBytes:    16 * 1024,
	}
	gameAddress := strings.TrimSpace(os.Getenv("LPSH_GAME_LISTEN"))
	if gameAddress == "" {
		gameAddress = direct.DefaultGameAddress
	}
	managementAddress := strings.TrimSpace(os.Getenv("LPSH_MANAGEMENT_LISTEN"))
	if managementAddress == "" {
		managementAddress = direct.DefaultManagementAddress
	}
	gameServer := direct.New(logger)
	if err := gameServer.Start(gameAddress, managementAddress); err != nil {
		logger.Error("direct game listener failed", "error", err)
		os.Exit(1)
	}
	var mapper *direct.UPnPMapper
	if !strings.EqualFold(strings.TrimSpace(os.Getenv("LPSH_UPNP")), "false") &&
		strings.TrimSpace(os.Getenv("LPSH_UPNP")) != "0" {
		_, portText, splitErr := net.SplitHostPort(gameAddress)
		portValue, parseErr := strconv.ParseUint(portText, 10, 16)
		if splitErr == nil && parseErr == nil {
			mapper = direct.NewUPnPMapper(logger, gameServer.SetNetworkStatus)
			mapper.Start(ctx, uint16(portValue))
		}
	} else {
		gameServer.SetNetworkStatus(direct.LocalNetworkStatus(gameServer.GameAddress(), "disabled"))
	}
	stopping := make(chan os.Signal, 1)
	signal.Notify(stopping, syscall.SIGINT, syscall.SIGTERM)
	go func() {
		logger.Info("server listening", "address", address)
		if err := httpServer.ListenAndServe(); err != nil && err != http.ErrServerClosed {
			logger.Error("server stopped unexpectedly", "error", err)
			os.Exit(1)
		}
	}()
	select {
	case <-stopping:
		logger.Info("shutdown signal received")
	case <-gameServer.ShutdownRequested():
		logger.Info("launcher requested shutdown")
	}
	shutdown, cancel := context.WithTimeout(context.Background(), 10*time.Second)
	defer cancel()
	if mapper != nil {
		mapper.Close()
	}
	_ = gameServer.Close(shutdown)
	_ = httpServer.Shutdown(shutdown)
}
