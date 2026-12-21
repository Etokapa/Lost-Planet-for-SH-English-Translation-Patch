package direct

import (
	"context"
	"errors"
	"fmt"
	"log/slog"
	"net"
	"strings"
	"sync"
	"time"

	"github.com/huin/goupnp/dcps/internetgateway1"
	"github.com/huin/goupnp/dcps/internetgateway2"
)

const mappingLeaseSeconds = 3600

func listenerLoopback(address string) bool {
	host, _, err := net.SplitHostPort(address)
	return err == nil && net.ParseIP(host).IsLoopback()
}

// Interface discovery only: never contact a router or an external service when
// UPnP is disabled. Report the actual bound address for explicit/loopback binds.
func LocalNetworkStatus(address, state string) NetworkStatus {
	status := NetworkStatus{MappingState: state}
	host, port, err := net.SplitHostPort(address)
	if err != nil {
		return status
	}
	if ip := net.ParseIP(host); ip != nil && !ip.IsUnspecified() {
		status.LANAddress = net.JoinHostPort(host, port)
	} else if lan, err := localAddress(); err == nil {
		status.LANAddress = net.JoinHostPort(lan, port)
	}
	return status
}

type portMapper interface {
	AddPortMapping(string, uint16, string, uint16, string, bool, string, uint32) error
	DeletePortMapping(string, uint16, string) error
	GetExternalIPAddress() (string, error)
}

type UPnPMapper struct {
	logger   *slog.Logger
	mu       sync.Mutex
	client   portMapper
	port     uint16
	cancel   context.CancelFunc
	onStatus func(NetworkStatus)
}

func NewUPnPMapper(logger *slog.Logger, onStatus func(NetworkStatus)) *UPnPMapper {
	return &UPnPMapper{logger: logger, onStatus: onStatus}
}

func (m *UPnPMapper) Start(parent context.Context, port uint16) {
	ctx, cancel := context.WithCancel(parent)
	m.cancel = cancel
	go m.run(ctx, port)
}

func (m *UPnPMapper) Close() {
	if m.cancel != nil {
		m.cancel()
	}
	m.mu.Lock()
	client, port := m.client, m.port
	m.mu.Unlock()
	if client != nil {
		_ = client.DeletePortMapping("", port, "TCP")
	}
}

func (m *UPnPMapper) run(ctx context.Context, port uint16) {
	internal, err := localAddress()
	if err != nil {
		m.update(NetworkStatus{MappingState: "failed: " + err.Error()})
		return
	}
	lan := net.JoinHostPort(internal, fmt.Sprint(port))
	m.update(NetworkStatus{LANAddress: lan, MappingState: "discovering"})
	client, err := discoverMapper()
	if err != nil {
		m.update(NetworkStatus{LANAddress: lan, MappingState: "unavailable: " + err.Error()})
		m.manualInstructions(lan, port)
		return
	}
	m.mu.Lock()
	m.client, m.port = client, port
	m.mu.Unlock()
	if err = m.mapPort(client, internal, port); err != nil {
		m.update(NetworkStatus{LANAddress: lan, MappingState: "failed: " + err.Error()})
		m.manualInstructions(lan, port)
		return
	}
	external, externalErr := client.GetExternalIPAddress()
	if externalErr != nil || net.ParseIP(strings.TrimSpace(external)) == nil {
		external = ""
	}
	cgnat := probableCGNAT(external)
	status := NetworkStatus{LANAddress: lan, MappingState: "mapped", ProbableCGNAT: cgnat}
	if external != "" {
		status.ExternalAddress = net.JoinHostPort(external, fmt.Sprint(port))
	}
	m.update(status)
	m.logger.Info("UPnP TCP mapping ready", "lan", status.LANAddress,
		"external", status.ExternalAddress, "probableCGNAT", cgnat)

	ticker := time.NewTicker(30 * time.Minute)
	defer ticker.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-ticker.C:
			if err := m.mapPort(client, internal, port); err != nil {
				status.MappingState = "renewal failed: " + err.Error()
				m.update(status)
			}
		}
	}
}

func (m *UPnPMapper) manualInstructions(lan string, port uint16) {
	m.logger.Warn("UPnP mapping unavailable",
		"portForward", fmt.Sprintf("Forward TCP %d to %s", port, lan),
		"firewall", fmt.Sprintf(
			"Allow lpsh-server.exe on Private networks or allow inbound TCP %d", port))
}

func (m *UPnPMapper) mapPort(client portMapper, internal string, port uint16) error {
	return client.AddPortMapping("", port, "TCP", port, internal, true,
		"Lost Planet SH direct multiplayer", mappingLeaseSeconds)
}

func (m *UPnPMapper) update(status NetworkStatus) {
	if m.onStatus != nil {
		m.onStatus(status)
	}
}

func discoverMapper() (portMapper, error) {
	if clients, _, err := internetgateway2.NewWANIPConnection2Clients(); err == nil &&
		len(clients) > 0 {
		return clients[0], nil
	}
	if clients, _, err := internetgateway2.NewWANIPConnection1Clients(); err == nil &&
		len(clients) > 0 {
		return clients[0], nil
	}
	if clients, _, err := internetgateway1.NewWANIPConnection1Clients(); err == nil &&
		len(clients) > 0 {
		return clients[0], nil
	}
	if clients, _, err := internetgateway1.NewWANPPPConnection1Clients(); err == nil &&
		len(clients) > 0 {
		return clients[0], nil
	}
	return nil, errors.New("no IGD v2/v1 gateway found")
}

func localAddress() (string, error) {
	type candidate struct {
		address string
		score   int
	}
	var best candidate
	interfaces, err := net.Interfaces()
	if err != nil {
		return "", err
	}
	for _, adapter := range interfaces {
		if adapter.Flags&net.FlagUp == 0 || adapter.Flags&net.FlagLoopback != 0 {
			continue
		}
		addresses, _ := adapter.Addrs()
		for _, address := range addresses {
			host, _, _ := net.ParseCIDR(address.String())
			ip := host.To4()
			if ip == nil || !ip.IsPrivate() || isSharedCarrierIP(ip) {
				continue
			}
			score := 1
			if ip[0] == 192 && ip[1] == 168 {
				score = 4
			} else if ip[0] == 10 {
				score = 3
			} else if ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31 {
				score = 2
			}
			if score > best.score {
				best = candidate{address: ip.String(), score: score}
			}
		}
	}
	if best.address == "" {
		return "", errors.New("LAN IPv4 address not found")
	}
	return best.address, nil
}

func probableCGNAT(value string) bool {
	ip := net.ParseIP(strings.TrimSpace(value))
	if ip == nil {
		return false
	}
	if ip.IsPrivate() || ip.IsLoopback() || ip.IsLinkLocalUnicast() {
		return true
	}
	return isSharedCarrierIP(ip)
}

func isSharedCarrierIP(ip net.IP) bool {
	ip4 := ip.To4()
	return ip4 != nil && ip4[0] == 100 && ip4[1] >= 64 && ip4[1] <= 127
}
