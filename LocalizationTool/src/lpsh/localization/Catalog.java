package lpsh.localization;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collection;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

public final class Catalog {
    private final Map<String, Message> messages = new LinkedHashMap<>();

    public void put(Message message) {
        messages.put(message.key(), message);
    }

    public Message get(String key) {
        return messages.get(key);
    }

    public Collection<Message> messages() {
        return messages.values();
    }

    public int size() {
        return messages.size();
    }

    public void write(Path path, String locale) throws IOException {
        Files.createDirectories(path.toAbsolutePath().getParent());
        StringBuilder out = new StringBuilder();
        out.append("msgid \"\"\n")
                .append("msgstr \"\"\n")
                .append("\"Project-Id-Version: Lost Planet SH\\n\"\n")
                .append("\"Language: ").append(escape(locale)).append("\\n\"\n")
                .append("\"Content-Type: text/plain; charset=UTF-8\\n\"\n")
                .append("\"Content-Transfer-Encoding: 8bit\\n\"\n\n");
        List<Message> sorted = new ArrayList<>(messages.values());
        sorted.sort(Comparator.comparing(Message::key));
        for (Message message : sorted) {
            out.append("#. format=").append(message.format())
                    .append(" maxLines=").append(message.maxLines())
                    .append(" maxColumns=").append(message.maxColumns()).append('\n');
            out.append("msgctxt \"").append(escape(message.key())).append("\"\n");
            out.append("msgid \"").append(escape(message.source())).append("\"\n");
            out.append("msgstr \"").append(escape(message.translation())).append("\"\n\n");
        }
        Files.writeString(path, out.toString(), StandardCharsets.UTF_8);
    }

    public void writeNativeBundle(Path path) throws IOException {
        Files.createDirectories(path.toAbsolutePath().getParent());
        StringBuilder out = new StringBuilder("# Generated from the UTF-8 PO catalog.\n");
        List<Message> sorted = new ArrayList<>(messages.values());
        sorted.sort(Comparator.comparing(Message::key));
        for (Message message : sorted) {
            out.append(escapeProperty(message.key(), true))
                    .append('=')
                    .append(escapeProperty(message.resolved(), false))
                    .append('\n');
        }
        Files.writeString(path, out.toString(), StandardCharsets.UTF_8);
    }

    public static Catalog read(Path path) throws IOException {
        Catalog catalog = new Catalog();
        List<String> lines = Files.readAllLines(path, StandardCharsets.UTF_8);
        String context = null;
        String source = "";
        String translation = "";
        String field = null;
        String format = "unknown";
        int maxLines = 0;
        int maxColumns = 0;
        for (int i = 0; i <= lines.size(); i++) {
            String line = i == lines.size() ? "" : lines.get(i);
            if (line.startsWith("#. ")) {
                String metadata = line.substring(3);
                for (String token : metadata.split("\\s+")) {
                    int equals = token.indexOf('=');
                    if (equals < 0) continue;
                    String name = token.substring(0, equals);
                    String value = token.substring(equals + 1);
                    if ("format".equals(name)) format = value;
                    if ("maxLines".equals(name)) maxLines = parseInt(value);
                    if ("maxColumns".equals(name)) maxColumns = parseInt(value);
                }
            } else if (line.startsWith("msgctxt ")) {
                context = unquote(line.substring("msgctxt ".length()));
                field = "context";
            } else if (line.startsWith("msgid ")) {
                source = unquote(line.substring("msgid ".length()));
                field = "source";
            } else if (line.startsWith("msgstr ")) {
                translation = unquote(line.substring("msgstr ".length()));
                field = "translation";
            } else if (line.startsWith("\"")) {
                String value = unquote(line);
                if ("context".equals(field)) context += value;
                if ("source".equals(field)) source += value;
                if ("translation".equals(field)) translation += value;
            }
            if (line.isBlank() && context != null) {
                catalog.put(new Message(context, source, translation, format, maxLines, maxColumns));
                context = null;
                source = "";
                translation = "";
                field = null;
                format = "unknown";
                maxLines = 0;
                maxColumns = 0;
            }
        }
        return catalog;
    }

    private static int parseInt(String value) {
        try {
            return Integer.parseInt(value);
        } catch (NumberFormatException ignored) {
            return 0;
        }
    }

    private static String escape(String value) {
        if (value == null) return "";
        return value.replace("\\", "\\\\")
                .replace("\"", "\\\"")
                .replace("\r", "\\r")
                .replace("\n", "\\n")
                .replace("\t", "\\t");
    }

    private static String unquote(String value) {
        value = value.trim();
        if (value.length() >= 2 && value.startsWith("\"") && value.endsWith("\"")) {
            value = value.substring(1, value.length() - 1);
        }
        StringBuilder out = new StringBuilder();
        boolean escaped = false;
        for (int i = 0; i < value.length(); i++) {
            char c = value.charAt(i);
            if (!escaped) {
                if (c == '\\') escaped = true;
                else out.append(c);
                continue;
            }
            escaped = false;
            switch (c) {
                case 'n' -> out.append('\n');
                case 'r' -> out.append('\r');
                case 't' -> out.append('\t');
                case '\\' -> out.append('\\');
                case '"' -> out.append('"');
                default -> out.append(c);
            }
        }
        if (escaped) out.append('\\');
        return out.toString();
    }

    private static String escapeProperty(String value, boolean key) {
        StringBuilder out = new StringBuilder(value.length());
        for (int i = 0; i < value.length(); i++) {
            char c = value.charAt(i);
            switch (c) {
                case '\\' -> out.append("\\\\");
                case '\n' -> out.append("\\n");
                case '\r' -> out.append("\\r");
                case '\t' -> out.append("\\t");
                case '=', ':' -> {
                    if (key) out.append('\\');
                    out.append(c);
                }
                default -> out.append(c);
            }
        }
        return out.toString();
    }
}
