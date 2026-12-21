// Build-only loopback impairment fixture. Never shipped with the game.
package main

import (
	"flag"
	"fmt"
	"io"
	"math/rand"
	"net"
	"os"
	"sync"
	"time"
)

func delivery(now, previous time.Time, base, jitter time.Duration, rng *rand.Rand) time.Time {
	delay := base
	if jitter > 0 {
		delay += time.Duration(rng.Int63n(int64(jitter)*2+1)) - jitter
	}
	if delay < 0 {
		delay = 0
	}
	at := now.Add(delay)
	if at.Before(previous) {
		at = previous
	}
	return at
}

func pipe(destination, source net.Conn, delay, jitter time.Duration, seed int64) {
	type chunk struct {
		at    time.Time
		bytes []byte
	}
	queue := make(chan chunk, 128) // At most 4 MiB of queued byte-stream data.
	readDone := make(chan struct{})
	go func() {
		defer close(queue)
		defer close(readDone)
		rng := rand.New(rand.NewSource(seed))
		previous := time.Time{}
		for {
			buffer := make([]byte, 32768)
			count, err := source.Read(buffer)
			if count > 0 {
				previous = delivery(time.Now(), previous, delay, jitter, rng)
				queue <- chunk{previous, buffer[:count]}
			}
			if err != nil {
				return
			}
		}
	}()
	failed := false
	for next := range queue {
		if failed {
			continue
		}
		if wait := time.Until(next.at); wait > 0 {
			time.Sleep(wait)
		}
		buffer := next.bytes
		for len(buffer) > 0 {
			count, err := destination.Write(buffer)
			if err != nil || count == 0 {
				failed = true
				source.Close()
				break
			}
			buffer = buffer[count:]
		}
	}
	<-readDone
	if tcp, ok := destination.(*net.TCPConn); ok {
		tcp.CloseWrite()
	}
}

func run() error {
	listen := flag.String("listen", "127.0.0.1:27822", "loopback fixture listener")
	upstream := flag.String("upstream", "127.0.0.1:27820", "loopback game relay")
	latency := flag.Int("latency", 100, "added round-trip latency in milliseconds")
	jitter := flag.Int("jitter", 10, "one-way jitter in milliseconds")
	flag.Parse()
	if *latency < 0 || *latency > 1000 || *jitter < 0 || *jitter > 500 {
		return fmt.Errorf("invalid impairment settings")
	}
	for _, address := range []string{*listen, *upstream} {
		host, _, err := net.SplitHostPort(address)
		if err != nil || host != "127.0.0.1" {
			return fmt.Errorf("fixture only permits IPv4 loopback")
		}
	}
	listener, err := net.Listen("tcp", *listen)
	if err != nil {
		return err
	}
	defer listener.Close()
	fmt.Println("ready")
	// Retain the listener across explicit game disconnect/reconnect acceptance.
	// Each connection has independent ordered queues and deterministic jitter.
	for connection := 1; ; connection++ {
		client, err := listener.Accept()
		if err != nil {
			return err
		}
		server, err := net.DialTimeout("tcp", *upstream, 5*time.Second)
		if err != nil {
			client.Close()
			continue
		}
		fmt.Printf("connection %d\n", connection)
		var workers sync.WaitGroup
		workers.Add(2)
		for i, pair := range [][2]net.Conn{{server, client}, {client, server}} {
			go func(index int, to, from net.Conn) {
				defer workers.Done()
				pipe(to, from, time.Duration(*latency)*time.Millisecond/2, time.Duration(*jitter)*time.Millisecond, int64(index+1))
			}(i, pair[0], pair[1])
		}
		workers.Wait()
		client.Close()
		server.Close()
	}
}

func main() {
	if err := run(); err != nil && err != io.EOF {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
