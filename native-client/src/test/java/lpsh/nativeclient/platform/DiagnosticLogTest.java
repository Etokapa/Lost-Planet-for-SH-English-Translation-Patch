package lpsh.nativeclient.platform;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.nio.file.Files;
import java.nio.file.Path;

import static org.junit.jupiter.api.Assertions.assertTrue;

class DiagnosticLogTest {
    @TempDir
    Path temporary;

    @Test
    void criticalFailureIncludesCompleteStackTraceWhenDiagnosticsAreDisabled() throws Exception {
        DiagnosticLog log = new DiagnosticLog(false, temporary);
        log.writeThrowable("FATAL", new IllegalStateException("controller failure"));

        String contents = Files.readString(log.path());
        assertTrue(contents.contains("FATAL"));
        assertTrue(contents.contains("IllegalStateException: controller failure"));
        assertTrue(contents.contains("DiagnosticLogTest"));
    }
}
