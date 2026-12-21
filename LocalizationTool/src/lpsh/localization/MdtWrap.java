package lpsh.localization;

import java.util.StringJoiner;

/** Explicit phone dialogue layout: pipes separate display rows, not records. */
final class MdtWrap {
    private MdtWrap() {}
    static String wrap(String text, int width) {
        if (width < 1) throw new IllegalArgumentException("Width must be positive");
        StringJoiner result = new StringJoiner("|");
        rows: for (String row : text.replace("\r\n", "|").replace('\r', '|').replace('\n', '|').split("\\|", -1)) {
            while (row.codePointCount(0, row.length()) > width) {
                int end = row.offsetByCodePoints(0, width), split = end;
                while (split > 0 && !Character.isWhitespace(row.codePointAt(split)))
                    split = row.offsetByCodePoints(split, -1);
                if (split == 0 || row.substring(0, split).isBlank()) {
                    result.add(row.substring(0, end));
                    row = row.substring(end);
                } else {
                    result.add(row.substring(0, split).stripTrailing());
                    row = row.substring(split).stripLeading();
                    if (row.isEmpty()) continue rows;
                }
            }
            result.add(row);
        }
        return result.toString();
    }
}
