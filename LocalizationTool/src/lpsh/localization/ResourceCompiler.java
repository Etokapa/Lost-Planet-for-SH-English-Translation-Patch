package lpsh.localization;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.Charset;
import java.nio.charset.CharsetEncoder;
import java.nio.charset.CodingErrorAction;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

final class ResourceCompiler {
    static final Charset CP932 = Charset.forName("windows-31j");
    private static final Pattern RC_TEXT = Pattern.compile(
            "(?m)(\\b(?:CAPTION|LTEXT|CTEXT|SELECTTEXT)\\b[^\\r\\n\"]*)\"([^\"]*)\"");

    record ZipItem(String name, byte[] bytes, long time, boolean directory) {}
    record TextLine(String content, String ending) {}
    record RcField(int ordinal, String kind, String text) {}

    Catalog extract(Path baseJar, Path editedRoot) throws IOException {
        Catalog catalog = new Catalog();
        for (ZipItem item : readZip(Files.readAllBytes(baseJar))) {
            if (item.directory()) continue;
            String lower = item.name().toLowerCase(Locale.ROOT);
            if (lower.endsWith(".txt")) {
                byte[] overlay = readOverlay(editedRoot == null ? null : editedRoot.resolve(item.name()));
                extractText(catalog, "txt:top/" + item.name(), item.bytes(), overlay);
            } else if (lower.endsWith(".class")) {
                byte[] overlay = readOverlay(editedRoot == null ? null : editedRoot.resolve(item.name()));
                extractClass(catalog, item.name(), item.bytes(), overlay);
            } else if (lower.endsWith(".jar")) {
                extractNested(catalog, item.name(), item.bytes(), editedRoot);
            }
        }
        NativeMessages.addTo(catalog);
        return catalog;
    }

    void build(Path baseJar, Catalog catalog, Path output) throws IOException {
        List<ZipItem> top = readZip(Files.readAllBytes(baseJar));
        List<ZipItem> rebuilt = new ArrayList<>(top.size());
        for (ZipItem item : top) {
            if (item.directory()) {
                rebuilt.add(item);
                continue;
            }
            String lower = item.name().toLowerCase(Locale.ROOT);
            byte[] bytes = item.bytes();
            if (lower.endsWith(".txt")) {
                bytes = applyText("txt:top/" + item.name(), bytes, catalog);
            } else if (lower.endsWith(".class")) {
                bytes = applyClass(item.name(), bytes, catalog);
            } else if (lower.endsWith(".jar")) {
                bytes = applyNested(item.name(), bytes, catalog);
            }
            rebuilt.add(new ZipItem(item.name(), bytes, item.time(), false));
        }
        Path absolute = output.toAbsolutePath();
        Files.createDirectories(absolute.getParent());
        Path temporary = Files.createTempFile(absolute.getParent(), "lpsh-localized-", ".jar");
        try (OutputStream stream = Files.newOutputStream(temporary)) {
            writeZip(rebuilt, stream);
        }
        Files.move(temporary, absolute, StandardCopyOption.REPLACE_EXISTING);
    }

    List<String> validate(Catalog catalog) {
        List<String> problems = new ArrayList<>();
        for (Message message : catalog.messages()) {
            boolean translated = message.translation() != null && !message.translation().isEmpty();
            String value = translated ? message.translation() : message.source();
            if (translated) {
                if (message.translation().codePoints().anyMatch(EditorFrame::malformedCodePoint))
                    problems.add(message.key() + ": malformed character in translation");
                try {
                    encodeStrict(message.translation());
                } catch (CharacterCodingException exception) {
                    problems.add(message.key() + ": not encodable as CP932");
                }
            }
            if (!translated) continue;
            if (("txt".equals(message.format()) || "rc".equals(message.format())
                    || "mdt".equals(message.format()))
                    && (value.indexOf('\r') >= 0 || value.indexOf('\n') >= 0)) {
                problems.add(message.key() + ": translation must not add resource rows");
            }
            if ("rc".equals(message.format()) && value.indexOf('"') >= 0) {
                problems.add(message.key() + ": RC translation contains an unescaped quote");
            }
            String[] displayLines = "mdt".equals(message.format())
                    ? value.split("\\|", -1)
                    : new String[]{value};
            if (message.maxLines() > 0 && displayLines.length > message.maxLines()) {
                problems.add(message.key() + ": " + displayLines.length + " lines exceeds " + message.maxLines());
            }
            if (message.maxColumns() > 0) {
                for (String line : displayLines) {
                    if (line.codePointCount(0, line.length()) > message.maxColumns()) {
                        problems.add(message.key() + ": line exceeds " + message.maxColumns() + " columns");
                        break;
                    }
                }
            }
        }
        return problems;
    }

    private void extractNested(Catalog catalog, String archive, byte[] bytes, Path editedRoot) throws IOException {
        List<ZipItem> items;
        try {
            items = readZip(bytes);
        } catch (IOException exception) {
            return;
        }
        Path overlayDirectory = editedRoot == null ? null : editedRoot.resolve(stripExtension(archive));
        for (ZipItem item : items) {
            if (item.directory()) continue;
            String lower = item.name().toLowerCase(Locale.ROOT);
            byte[] overlay = readOverlay(overlayDirectory == null ? null : overlayDirectory.resolve(item.name()));
            if (lower.endsWith(".txt")) {
                extractText(catalog, "txt:" + archive + "/" + item.name(), item.bytes(), overlay);
            } else if (lower.endsWith(".rc")) {
                extractRc(catalog, archive, item.name(), item.bytes(), overlay);
            } else if (lower.endsWith(".mdt")) {
                extractMdt(catalog, archive, item.name(), item.bytes(), overlay);
            }
        }
    }

    private byte[] applyNested(String archive, byte[] bytes, Catalog catalog) throws IOException {
        List<ZipItem> items;
        try {
            items = readZip(bytes);
        } catch (IOException exception) {
            return bytes;
        }
        boolean changed = false;
        List<ZipItem> rebuilt = new ArrayList<>(items.size());
        for (ZipItem item : items) {
            if (item.directory()) {
                rebuilt.add(item);
                continue;
            }
            String lower = item.name().toLowerCase(Locale.ROOT);
            byte[] updated = item.bytes();
            if (lower.endsWith(".txt")) {
                updated = applyText("txt:" + archive + "/" + item.name(), updated, catalog);
            } else if (lower.endsWith(".rc")) {
                updated = applyRc(archive, item.name(), updated, catalog);
            } else if (lower.endsWith(".mdt")) {
                updated = applyMdt(archive, item.name(), updated, catalog);
            }
            changed |= !Arrays.equals(updated, item.bytes());
            rebuilt.add(new ZipItem(item.name(), updated, item.time(), false));
        }
        if (!changed) return bytes;
        ByteArrayOutputStream output = new ByteArrayOutputStream(bytes.length);
        writeZip(rebuilt, output);
        return output.toByteArray();
    }

    private void extractText(Catalog catalog, String prefix, byte[] sourceBytes, byte[] overlayBytes) {
        List<TextLine> source = splitLines(new String(sourceBytes, CP932));
        List<TextLine> overlay = overlayBytes == null ? List.of() : splitLines(new String(overlayBytes, CP932));
        for (int i = 0; i < source.size(); i++) {
            String text = source.get(i).content();
            if (text.isEmpty()) continue;
            String translated = i < overlay.size() ? overlay.get(i).content() : "";
            if (translated.equals(text)) translated = "";
            catalog.put(new Message(prefix + ":line:" + (i + 1), text, translated, "txt", 0, 0));
        }
    }

    private byte[] applyText(String prefix, byte[] bytes, Catalog catalog) throws CharacterCodingException {
        List<TextLine> lines = splitLines(new String(bytes, CP932));
        boolean changed = false;
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < lines.size(); i++) {
            TextLine line = lines.get(i);
            Message message = catalog.get(prefix + ":line:" + (i + 1));
            String value = hasTranslation(message) ? message.translation() : line.content();
            changed |= !value.equals(line.content());
            out.append(value).append(line.ending());
        }
        return changed ? encodeStrict(out.toString()) : bytes;
    }

    private void extractRc(Catalog catalog, String archive, String name, byte[] sourceBytes, byte[] overlayBytes) {
        List<RcField> source = rcFields(new String(sourceBytes, CP932));
        List<RcField> overlay = overlayBytes == null ? List.of() : rcFields(new String(overlayBytes, CP932));
        for (int i = 0; i < source.size(); i++) {
            RcField field = source.get(i);
            String translated = i < overlay.size() ? overlay.get(i).text() : "";
            if (translated.equals(field.text())) translated = "";
            catalog.put(new Message(rcKey(archive, name, field), field.text(), translated, "rc", 0, 0));
        }
    }

    private byte[] applyRc(String archive, String name, byte[] bytes, Catalog catalog) throws CharacterCodingException {
        String source = new String(bytes, CP932);
        Matcher matcher = RC_TEXT.matcher(source);
        StringBuffer out = new StringBuffer();
        int ordinal = 0;
        boolean changed = false;
        while (matcher.find()) {
            String kind = firstToken(matcher.group(1));
            RcField field = new RcField(ordinal++, kind, matcher.group(2));
            Message message = catalog.get(rcKey(archive, name, field));
            String replacement = hasTranslation(message) ? message.translation() : field.text();
            changed |= !replacement.equals(field.text());
            String whole = matcher.group(1) + "\"" + replacement + "\"";
            matcher.appendReplacement(out, Matcher.quoteReplacement(whole));
        }
        matcher.appendTail(out);
        return changed ? encodeStrict(out.toString()) : bytes;
    }

    private void extractMdt(Catalog catalog, String archive, String name, byte[] sourceBytes, byte[] overlayBytes)
            throws IOException {
        MdtCodec.Layout source;
        MdtCodec.Layout overlay;
        try {
            source = MdtCodec.locate(sourceBytes, CP932);
            overlay = overlayBytes == null ? null : MdtCodec.locate(overlayBytes, CP932);
        } catch (IOException exception) {
            throw new IOException(archive + "/" + name + ": " + exception.getMessage(), exception);
        }
            for (MdtCodec.Event event : source.events()) {
                String translated = "";
                if (overlay != null && event.ordinal() < overlay.events().size()) {
                    String candidate = overlay.events().get(event.ordinal()).text();
                    if (!candidate.isEmpty()) {
                        String normalized = wrapMdt(normalizePreservationText(candidate), 24);
                        if (!normalized.equals(event.text())) {
                            translated = normalized;
                        }
                    }
                }
                catalog.put(new Message(mdtKey(archive, name, event), event.text(), translated, "mdt", 5, 24));
            }
    }

    private byte[] applyMdt(String archive, String name, byte[] bytes, Catalog catalog) throws IOException {
        MdtCodec.Layout layout = MdtCodec.locate(bytes, CP932);
        Map<Integer, byte[]> replacements = new HashMap<>();
        for (MdtCodec.Event event : layout.events()) {
            Message message = catalog.get(mdtKey(archive, name, event));
            if (hasTranslation(message) && !message.translation().equals(event.text())) {
                replacements.put(event.ordinal(), encodeStrict(message.translation()));
            }
        }
        return replacements.isEmpty() ? bytes : MdtCodec.replace(bytes, layout, replacements);
    }

    private void extractClass(Catalog catalog, String name, byte[] sourceBytes, byte[] overlayBytes) throws IOException {
        ClassStrings.Parsed source = ClassStrings.parse(sourceBytes);
        Map<Integer, String> overlay = new HashMap<>();
        if (overlayBytes != null) {
            for (ClassStrings.Literal literal : ClassStrings.parse(overlayBytes).literals()) {
                overlay.put(literal.constantPoolIndex(), literal.value());
            }
        }
        for (ClassStrings.Literal literal : source.literals()) {
            String translated = overlay.getOrDefault(literal.constantPoolIndex(), "");
            boolean differs = !translated.isEmpty() && !translated.equals(literal.value());
            if (!ClassStrings.looksUserFacing(literal.value()) && !differs) continue;
            if (!differs) translated = "";
            catalog.put(new Message(classKey(name, literal.constantPoolIndex()), literal.value(),
                    translated, "class", 0, 0));
        }
    }

    private byte[] applyClass(String name, byte[] bytes, Catalog catalog) throws IOException {
        ClassStrings.Parsed parsed = ClassStrings.parse(bytes);
        Map<Integer, String> replacements = new HashMap<>();
        for (ClassStrings.Literal literal : parsed.literals()) {
            Message message = catalog.get(classKey(name, literal.constantPoolIndex()));
            if (hasTranslation(message) && !message.translation().equals(literal.value())) {
                replacements.put(literal.constantPoolIndex(), message.translation());
            }
        }
        return replacements.isEmpty() ? bytes : ClassStrings.replace(parsed, replacements);
    }

    private static String classKey(String name, int index) {
        return "class:" + name + ":cp:" + index;
    }

    private static String mdtKey(String archive, String name, MdtCodec.Event event) {
        return "mdt:" + archive + "/" + name + ":event:" + event.number() + ":" + event.ordinal();
    }

    private static String rcKey(String archive, String name, RcField field) {
        return "rc:" + archive + "/" + name + ":" + field.kind() + ":" + field.ordinal();
    }

    private static List<TextLine> splitLines(String text) {
        List<TextLine> lines = new ArrayList<>();
        int start = 0;
        for (int i = 0; i < text.length(); i++) {
            if (text.charAt(i) != '\n') continue;
            int contentEnd = i > start && text.charAt(i - 1) == '\r' ? i - 1 : i;
            String ending = contentEnd == i ? "\n" : "\r\n";
            lines.add(new TextLine(text.substring(start, contentEnd), ending));
            start = i + 1;
        }
        if (start < text.length() || text.isEmpty()) {
            lines.add(new TextLine(text.substring(start), ""));
        }
        return lines;
    }

    private static List<RcField> rcFields(String text) {
        List<RcField> fields = new ArrayList<>();
        Matcher matcher = RC_TEXT.matcher(text);
        int ordinal = 0;
        while (matcher.find()) {
            fields.add(new RcField(ordinal++, firstToken(matcher.group(1)), matcher.group(2)));
        }
        return fields;
    }

    private static String firstToken(String prefix) {
        Matcher token = Pattern.compile("(CAPTION|LTEXT|CTEXT|SELECTTEXT)").matcher(prefix);
        return token.find() ? token.group(1) : "TEXT";
    }

    private static byte[] encodeStrict(String value) throws CharacterCodingException {
        CharsetEncoder encoder = CP932.newEncoder()
                .onMalformedInput(CodingErrorAction.REPORT)
                .onUnmappableCharacter(CodingErrorAction.REPORT);
        ByteBuffer buffer = encoder.encode(java.nio.CharBuffer.wrap(value));
        byte[] bytes = new byte[buffer.remaining()];
        buffer.get(bytes);
        return bytes;
    }

    private static byte[] readOverlay(Path path) throws IOException {
        return path != null && Files.isRegularFile(path) ? Files.readAllBytes(path) : null;
    }

    private static boolean hasTranslation(Message message) {
        return message != null && !message.translation().isEmpty();
    }

    private static String stripExtension(String name) {
        int dot = name.lastIndexOf('.');
        return dot < 0 ? name : name.substring(0, dot);
    }

    static String normalizePreservationText(String value) {
        String normalized = value.replace('\u2018', '\'')
                .replace('\u2019', '\'')
                .replace('\u201c', '"')
                .replace('\u201d', '"')
                .replace("\u2013", "-")
                .replace("\u2014", "-")
                .replace("\u2026", "...")
                .replace('\u00a0', ' ');
        StringBuilder cleaned = new StringBuilder(normalized.length());
        for (int offset = 0; offset < normalized.length();) {
            int codePoint = normalized.codePointAt(offset);
            offset += Character.charCount(codePoint);
            if (codePoint == 0xfffd || codePoint == 0 || (Character.isISOControl(codePoint)
                    && codePoint != '\r' && codePoint != '\n' && codePoint != '\t')) {
                continue;
            }
            cleaned.appendCodePoint(codePoint);
        }
        return cleaned.toString();
    }

    static String wrapMdt(String value, int width) {
        String normalized = value.replace('|', ' ').trim().replaceAll("\\s+", " ");
        if (normalized.isEmpty()) return "";
        List<String> lines = new ArrayList<>();
        StringBuilder line = new StringBuilder();
        for (String word : normalized.split(" ")) {
            int wordLength = word.codePointCount(0, word.length());
            if (wordLength > width) {
                if (!line.isEmpty()) {
                    lines.add(line.toString());
                    line.setLength(0);
                }
                int offset = 0;
                while (word.codePointCount(offset, word.length()) > width) {
                    int end = word.offsetByCodePoints(offset, width);
                    lines.add(word.substring(offset, end));
                    offset = end;
                }
                if (offset < word.length()) line.append(word.substring(offset));
                continue;
            }
            int proposed = line.isEmpty() ? wordLength
                    : line.toString().codePointCount(0, line.length()) + 1 + wordLength;
            if (proposed > width && !line.isEmpty()) {
                lines.add(line.toString());
                line.setLength(0);
            }
            if (!line.isEmpty()) line.append(' ');
            line.append(word);
        }
        if (!line.isEmpty()) lines.add(line.toString());
        return String.join("|", lines);
    }

    private static List<ZipItem> readZip(byte[] bytes) throws IOException {
        List<ZipItem> items = new ArrayList<>();
        try (ZipInputStream zip = new ZipInputStream(new ByteArrayInputStream(bytes), CP932)) {
            ZipEntry entry;
            while ((entry = zip.getNextEntry()) != null) {
                byte[] payload = entry.isDirectory() ? new byte[0] : zip.readAllBytes();
                items.add(new ZipItem(entry.getName(), payload, entry.getTime(), entry.isDirectory()));
            }
        }
        return items;
    }

    private static void writeZip(List<ZipItem> items, OutputStream output) throws IOException {
        try (ZipOutputStream zip = new ZipOutputStream(output, CP932)) {
            zip.setLevel(9);
            for (ZipItem item : items) {
                ZipEntry entry = new ZipEntry(item.name());
                if (item.time() >= 0) entry.setTime(item.time());
                zip.putNextEntry(entry);
                if (!item.directory()) zip.write(item.bytes());
                zip.closeEntry();
            }
        }
    }
}
