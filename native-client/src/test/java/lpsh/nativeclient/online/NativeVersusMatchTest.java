package lpsh.nativeclient.online;

import opendoja.host.OpenDoJaLaunchArgs;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class NativeVersusMatchTest {
    @AfterEach
    void reset() {
        System.clearProperty(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING);
        System.clearProperty(OpenDoJaLaunchArgs.LPSH_MATCH_MODE);
        System.clearProperty("lpsh.directGameMode");
    }

    @Test
    void assignsDirectHostAndJoinWithoutCarrierMatching() {
        System.setProperty(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING, "true");
        System.setProperty("lpsh.directGameMode", "versus");

        FakeMenu host = new FakeMenu();
        System.setProperty(OpenDoJaLaunchArgs.LPSH_MATCH_MODE, "create");
        assertTrue(NativeVersusMatch.connectIfReady(host, false));
        assertEquals(1, host.p2p.host);
        assertEquals(6, host.p2p.NowStatus);
        assertEquals(4, host.req_next_free_scene);
        assertTrue(host.sc_chenge_flag);

        FakeMenu join = new FakeMenu();
        System.setProperty(OpenDoJaLaunchArgs.LPSH_MATCH_MODE, "join");
        assertTrue(NativeVersusMatch.connectIfReady(join, false));
        assertEquals(2, join.p2p.host);
        assertEquals(7, join.p2p.NowStatus);
    }

    @Test
    void leavesOtherScenesAndCoopUntouched() {
        System.setProperty(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING, "true");
        System.setProperty(OpenDoJaLaunchArgs.LPSH_MATCH_MODE, "create");
        FakeMenu menu = new FakeMenu();
        menu.sc_free_scene = 1;
        assertFalse(NativeVersusMatch.connectIfReady(menu, false));
        menu.sc_free_scene = 9;
        System.setProperty("lpsh.directGameMode", "coop");
        assertFalse(NativeVersusMatch.connectIfReady(menu, false));
        System.setProperty("lpsh.directGameMode", "versus");
        assertFalse(NativeVersusMatch.connectIfReady(menu, true));
    }

    private static final class FakeMenu {
        private int sc_free_scene = 9;
        private int req_next_free_scene = 9;
        private boolean sc_chenge_flag;
        private final FakeP2p p2p = new FakeP2p();
    }

    public static final class FakeP2p {
        private int host;
        public int NowStatus = 5;

        public int GetNowStatus() { return NowStatus; }
        public void SetHost(int value) { host = value; }
        public void SetConnectMode(String address, int port, int role) {
            NowStatus = role == 1 ? 6 : 7;
        }
    }
}
