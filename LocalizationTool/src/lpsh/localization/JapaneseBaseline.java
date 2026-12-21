package lpsh.localization;

import java.util.*;

/** Pair original reference text with stable slots in the English-layout build. */
final class JapaneseBaseline {
    private static final String ROW = ":line:";
    private JapaneseBaseline() {}

    static Catalog migrate(Catalog original, Catalog patched, Catalog previous) {
        Map<String, List<Message>> sourceRows = rows(original), targetRows = rows(patched);
        Map<String, String> references = new HashMap<>();
        for (var entry : targetRows.entrySet()) {
            String resource = entry.getKey();
            List<Message> targets = entry.getValue(), sources = sourceRows.getOrDefault(resource, List.of());
            int block = resource.equals("txt:top/lp_area.txt") ? 5 : resource.startsWith("txt:lp_mission.jar/") ? 8 : 0;
            if (block > 0) {
                // These two resources are read in fixed-size records; empty
                // physical separator lines need not match across languages.
                for (int start = 0; start < targets.size(); start += block) {
                    int end = Math.min(start + block, targets.size());
                    int sourceStart = Math.min(start, sources.size());
                    int sourceEnd = Math.min(start + block, sources.size());
                    pair(targets.subList(start, end), sources.subList(sourceStart, sourceEnd), references);
                }
            } else pair(targets, sources, references);
        }

        Catalog result = new Catalog();
        int carried = 0, seeded = 0, repaired = 0;
        for (Message target : patched.messages()) {
            Message old = previous.get(target.key()), jp = original.get(target.key());
            String source = target.format().equals("txt") ? references.getOrDefault(target.key(), "")
                    : jp == null ? "" : visible(jp.source(), jp.format());
            if (target.format().equals("native-ui")) source = target.source();
            boolean edited = old != null && !old.translation().isEmpty();
            String prior = edited ? old.translation() : target.resolved();
            String clean = visible(prior, target.format());
            if (!clean.equals(prior)) repaired++;
            if (!edited && target.format().equals("mdt") && !source.equals(clean) && !fitsMdt(clean))
                clean = ResourceCompiler.wrapMdt(ResourceCompiler.normalizePreservationText(clean), 24);
            String translation = edited || !source.equals(clean) ? clean : "";
            if (edited) carried++;
            else if (!translation.isEmpty()) seeded++;
            result.put(new Message(target.key(), source, translation, target.format(), target.maxLines(), target.maxColumns()));
        }
        // A prior catalog may contain a custom or retired slot. Do not silently
        // discard the user's text just because the current base has no target.
        for (Message old : previous.messages()) if (result.get(old.key()) == null && !old.translation().isEmpty()) {
            Message jp = original.get(old.key());
            result.put(new Message(old.key(), jp == null ? "" : visible(jp.source(), jp.format()),
                    visible(old.translation(), old.format()), old.format(), old.maxLines(), old.maxColumns()));
            carried++;
        }
        System.out.printf("Migrated %d explicit translations; seeded %d patched/edited slots; cleaned %d padded or damaged values%n", carried, seeded, repaired);
        return result;
    }

    private static Map<String, List<Message>> rows(Catalog catalog) {
        Map<String, List<Message>> resources = new HashMap<>();
        for (Message message : catalog.messages()) if (message.format().equals("txt")) {
            int marker = message.key().lastIndexOf(ROW);
            if (marker >= 0) resources.computeIfAbsent(message.key().substring(0, marker), ignored -> new ArrayList<>()).add(message);
        }
        for (var group : resources.values()) group.sort(Comparator.comparingInt(m -> Integer.parseInt(m.key().substring(m.key().lastIndexOf(ROW) + ROW.length()))));
        return resources;
    }

    private static void pair(List<Message> targets, List<Message> sources, Map<String, String> references) {
        for (int i = 0; i < Math.min(targets.size(), sources.size()); i++) {
            int end = i == targets.size() - 1 ? sources.size() : i + 1;
            StringJoiner reference = new StringJoiner("\n");
            for (int j = i; j < end; j++) reference.add(visible(sources.get(j).source(), "txt"));
            references.put(targets.get(i).key(), reference.toString());
        }
    }

    private static boolean fitsMdt(String value) {
        String[] lines = value.split("\\|", -1);
        return lines.length <= 5 && Arrays.stream(lines).allMatch(line -> line.codePointCount(0, line.length()) <= 24);
    }

    static String visible(String value, String format) {
        if (format.equals("mdt")) {
            int nul = value.indexOf('\0');
            if (nul >= 0) value = value.substring(0, nul);
        }
        // The two damaged patch MDT slots end in nonprinting junk after
        // complete English prose. Keep any interior replacement glyph visible
        // so validation refuses an unresolved character rather than guessing.
        return value.replaceAll("[\\x00-\\x08\\x0B\\x0C\\x0E-\\x1F\\x7F-\\x9F]", "")
                .replaceAll("(?<=[.!?])\\x{FFFD}+$", "");
    }
}
