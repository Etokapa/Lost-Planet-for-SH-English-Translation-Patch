package lpsh.nativeclient.online;

import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class DirectOnlineClientTest {
    @Test
    void parsesHostPortAndIpv6Addresses() {
        var host = DirectOnlineClient.parseAddress("example.test:28000", 27020);
        assertEquals("example.test", host.getHostString());
        assertEquals(28000, host.getPort());
        var ipv6 = DirectOnlineClient.parseAddress("[::1]:27021", 27020);
        assertEquals("0:0:0:0:0:0:0:1", ipv6.getAddress().getHostAddress());
        assertEquals(27021, ipv6.getPort());
    }

    @Test
    void identifiesOnlyTheRequestedRegisteredHost() {
        String ready = "{\"registered\":true,\"gameMode\":\"versus\"}";
        assertTrue(DirectOnlineClient.isHostReady(ready, "versus"));
        assertFalse(DirectOnlineClient.isHostReady(ready, "coop"));
        assertFalse(DirectOnlineClient.isHostReady(
                "{\"registered\":false,\"gameMode\":\"versus\"}", "versus"));
    }
}
