package lpsh.nativeclient.input;

import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class LegacyInputBufferTest {
    @Test void preservesTwoCompleteTapsBetweenGameTicks() {
        LegacyInputBuffer.clear();
        LegacyInputBuffer.consume();
        LegacyInputBuffer.submit(1 << 22);
        LegacyInputBuffer.submit(0);
        LegacyInputBuffer.submit(1 << 22);
        LegacyInputBuffer.submit(0);
        assertEquals(1 << 22, LegacyInputBuffer.consume()[1]);
        assertEquals(1 << 22, LegacyInputBuffer.consume()[1]);
        assertEquals(0, LegacyInputBuffer.consume()[1]);
    }
}
