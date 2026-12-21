package lpsh.nativeclient.core;

import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;

class LegacyFrameTest {
    @Test
    void preservesExactlyThirtyTwoBytes() {
        byte[] bytes = new byte[LegacyFrame.SIZE];
        for (int index = 0; index < bytes.length; index++) {
            bytes[index] = (byte) index;
        }
        assertArrayEquals(bytes, new LegacyFrame(bytes).bytes());
        assertThrows(IllegalArgumentException.class, () -> new LegacyFrame(new byte[31]));
        assertThrows(IllegalArgumentException.class, () -> new LegacyFrame(new byte[33]));
    }
}
