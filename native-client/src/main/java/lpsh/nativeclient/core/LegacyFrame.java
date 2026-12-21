package lpsh.nativeclient.core;

import java.util.Arrays;

public final class LegacyFrame {
    public static final int SIZE = 32;
    private final byte[] bytes;

    public LegacyFrame(byte[] bytes) {
        if (bytes == null || bytes.length != SIZE) {
            throw new IllegalArgumentException("Lost Planet multiplayer frames are exactly 32 bytes");
        }
        this.bytes = bytes.clone();
    }

    public byte[] bytes() {
        return bytes.clone();
    }

    @Override
    public boolean equals(Object other) {
        return other instanceof LegacyFrame frame && Arrays.equals(bytes, frame.bytes);
    }

    @Override
    public int hashCode() {
        return Arrays.hashCode(bytes);
    }
}
