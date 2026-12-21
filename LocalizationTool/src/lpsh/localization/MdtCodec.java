package lpsh.localization;

import java.io.ByteArrayOutputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.Charset;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;

final class MdtCodec {
    record Event(int ordinal, int number, int fixedOffset, int textOffset, int textLength, String text) {}
    record Layout(int eventCountOffset, int triggerOffset, List<Event> events) {}

    private MdtCodec() {}

    static Layout locate(byte[] data, Charset charset) throws IOException {
        List<Layout> candidates = new ArrayList<>();
        for (int start = 8; start + 4 < data.length; start++) {
            int count = u16(data, start);
            if (count == 0 || count > 512) continue;
            int offset = start + 2;
            List<Event> events = new ArrayList<>(count);
            boolean valid = true;
            for (int i = 0; i < count; i++) {
                if (offset + 20 > data.length) {
                    valid = false;
                    break;
                }
                int fixedOffset = offset;
                int eventNumber = s16(data, offset);
                int textLength = u16(data, offset + 18);
                int textOffset = offset + 20;
                if (textLength > 8192 || textOffset + textLength > data.length) {
                    valid = false;
                    break;
                }
                String text = new String(data, textOffset, textLength, charset);
                events.add(new Event(i, eventNumber, fixedOffset, textOffset, textLength, text));
                offset = textOffset + textLength;
            }
            if (!valid || offset + 2 > data.length) continue;
            int triggerCount = u16(data, offset);
            long end = (long) offset + 2L + (long) triggerCount * 20L;
            if (end == data.length) {
                candidates.add(new Layout(start, offset, List.copyOf(events)));
            }
        }
        if (candidates.isEmpty()) {
            throw new IOException("Could not locate MDT event table");
        }
        return candidates.stream()
                .max(java.util.Comparator
                        .comparingInt((Layout layout) -> layout.events().size())
                        .thenComparingInt(layout -> -layout.eventCountOffset()))
                .orElseThrow();
    }

    static byte[] replace(byte[] original, Layout layout, Map<Integer, byte[]> replacements) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream(original.length);
        DataOutputStream out = new DataOutputStream(bytes);
        out.write(original, 0, layout.eventCountOffset() + 2);
        for (Event event : layout.events()) {
            out.write(original, event.fixedOffset(), 18);
            byte[] text = replacements.getOrDefault(event.ordinal(),
                    Arrays.copyOfRange(original, event.textOffset(), event.textOffset() + event.textLength()));
            if (text.length > 0xffff) {
                throw new IOException("MDT event " + event.number() + " exceeds 65535 bytes");
            }
            out.writeShort(text.length);
            out.write(text);
        }
        out.write(original, layout.triggerOffset(), original.length - layout.triggerOffset());
        out.flush();
        return bytes.toByteArray();
    }

    private static int u16(byte[] data, int offset) {
        return Short.toUnsignedInt(s16(data, offset));
    }

    private static short s16(byte[] data, int offset) {
        return ByteBuffer.wrap(data, offset, 2).order(ByteOrder.BIG_ENDIAN).getShort();
    }
}
