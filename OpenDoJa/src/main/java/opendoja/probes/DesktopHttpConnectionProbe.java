package opendoja.probes;

import opendoja.host.DesktopHttpConnection;
import opendoja.host.OpenDoJaLaunchArgs;

import javax.microedition.io.Connector;
import java.net.URL;

public final class DesktopHttpConnectionProbe {
    private DesktopHttpConnectionProbe() {
    }

    public static void main(String[] args) throws Exception {
        verifyConfiguredHostOverridesAnyRequestHost();
        verifyConfiguredHostPreservesOriginalPortAndPath();
        verifyBlankOverrideDisablesRewriting();
        verifyDirectHostRoleElection();
        verifyDirectJoinRoleElection();
        verifyLogSink();

        System.out.println("Desktop HTTP connection probe OK");
    }

    private static void verifyConfiguredHostOverridesAnyRequestHost() throws Exception {
        withOverride("override.example", () -> {
            DesktopHttpConnection connection = new DesktopHttpConnection(
                    new URL("http://game.example/path/file?a=1#frag"),
                    Connector.READ,
                    false);
            check("http://override.example/path/file?a=1#frag".equals(connection.getURL()),
                    "configured host should replace any outbound request host");
        });
    }

    private static void verifyConfiguredHostPreservesOriginalPortAndPath() throws Exception {
        withOverride("localhost", () -> {
            DesktopHttpConnection connection = new DesktopHttpConnection(
                    new URL("http://another-host.test:8080/path"),
                    Connector.READ,
                    false);
            check("http://localhost:8080/path".equals(connection.getURL()),
                    "configured host should preserve the original scheme, port, and path");
        });
    }

    private static void verifyBlankOverrideDisablesRewriting() throws Exception {
        withOverride("", () -> {
            DesktopHttpConnection connection = new DesktopHttpConnection(
                    new URL("http://example.com/path"),
                    Connector.READ,
                    false);
            check("http://example.com/path".equals(connection.getURL()),
                    "blank override should leave requests unchanged");
        });
    }

    private static void verifyDirectHostRoleElection() throws Exception {
        withDirectMode("create", () -> {
            byte[] first = matchResponse();
            byte[] second = matchResponse();
            check(first.length == 0,
                    "direct host must initially appear unmatched and become connector");
            check("127.0.0.1:50".equals(new String(second,
                            java.nio.charset.StandardCharsets.US_ASCII)),
                    "direct host must receive the synthetic peer on its second poll");
        });
    }

    private static void verifyDirectJoinRoleElection() throws Exception {
        withDirectMode("join", () -> check("127.0.0.1:50".equals(new String(
                        matchResponse(), java.nio.charset.StandardCharsets.US_ASCII)),
                "direct join must become listener on its first poll"));
    }

    private static void verifyLogSink() {
        java.util.List<String> records = new java.util.ArrayList<>();
        opendoja.host.OpenDoJaLog.configure(opendoja.host.OpenDoJaLog.Level.INFO);
        opendoja.host.OpenDoJaLog.configureSink(records::add);
        try {
            opendoja.host.OpenDoJaLog.info(DesktopHttpConnectionProbe.class, "sink-test");
            check(records.size() == 1 && records.getFirst().contains("sink-test"),
                    "embedding log sink did not receive the OpenDoJa record");
        } finally {
            opendoja.host.OpenDoJaLog.configureSink(null);
            opendoja.host.OpenDoJaLog.configure(opendoja.host.OpenDoJaLog.Level.OFF);
        }
    }

    private static byte[] matchResponse() throws Exception {
        DesktopHttpConnection connection = new DesktopHttpConnection(
                new URL("http://legacy.example/match.php?uid=TEST"),
                Connector.READ,
                false);
        try (var input = connection.openInputStream()) {
            return input.readAllBytes();
        }
    }

    private static void withDirectMode(String mode, ThrowingRunnable runnable) throws Exception {
        String previousEnabled = System.getProperty(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING);
        String previousMode = System.getProperty(OpenDoJaLaunchArgs.LPSH_MATCH_MODE);
        try {
            System.setProperty(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING, "true");
            System.setProperty(OpenDoJaLaunchArgs.LPSH_MATCH_MODE, mode);
            runnable.run();
        } finally {
            restore(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING, previousEnabled);
            restore(OpenDoJaLaunchArgs.LPSH_MATCH_MODE, previousMode);
        }
    }

    private static void restore(String key, String value) {
        if (value == null) {
            System.clearProperty(key);
        } else {
            System.setProperty(key, value);
        }
    }

    private static void withOverride(String value, ThrowingRunnable runnable) throws Exception {
        String previous = System.getProperty(OpenDoJaLaunchArgs.HTTP_OVERRIDE_DOMAIN);
        try {
            if (value == null) {
                System.clearProperty(OpenDoJaLaunchArgs.HTTP_OVERRIDE_DOMAIN);
            } else {
                System.setProperty(OpenDoJaLaunchArgs.HTTP_OVERRIDE_DOMAIN, value);
            }
            runnable.run();
        } finally {
            if (previous == null) {
                System.clearProperty(OpenDoJaLaunchArgs.HTTP_OVERRIDE_DOMAIN);
            } else {
                System.setProperty(OpenDoJaLaunchArgs.HTTP_OVERRIDE_DOMAIN, previous);
            }
        }
    }

    private static void check(boolean condition, String message) {
        if (!condition) {
            throw new IllegalStateException(message);
        }
    }

    @FunctionalInterface
    private interface ThrowingRunnable {
        void run() throws Exception;
    }
}
