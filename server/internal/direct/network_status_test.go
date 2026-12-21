package direct

import "testing"

func TestDisabledMappingReportsBoundAddress(t *testing.T) {
	for _, address := range []string{"127.0.0.1:27020", "[::1]:29020", "192.168.3.20:30020"} {
		status := LocalNetworkStatus(address, "disabled")
		if status.LANAddress != address || status.MappingState != "disabled" || status.ExternalAddress != "" || status.ProbableCGNAT {
			t.Fatalf("unexpected offline interface status: %+v", status)
		}
	}
	if !listenerLoopback("127.0.0.1:27020") || !listenerLoopback("[::1]:27020") || listenerLoopback("0.0.0.0:27020") || listenerLoopback("[::]:27020") {
		t.Fatal("local/public listener classification failed")
	}
}
