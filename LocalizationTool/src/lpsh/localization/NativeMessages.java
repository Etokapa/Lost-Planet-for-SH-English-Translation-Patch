package lpsh.localization;

import java.util.LinkedHashMap;
import java.util.Map;

final class NativeMessages {
    private static final Map<String, String> MATCH_HISTORY = messages();

    private NativeMessages() {
    }

    static void addTo(Catalog catalog) {
        MATCH_HISTORY.forEach((key, source) -> catalog.put(new Message(
                "native:match-history:" + key, source, "", "native", 1, 40)));
    }

    static void addMissingTo(Catalog catalog) {
        MATCH_HISTORY.forEach((key, source) -> {
            String context = "native:match-history:" + key;
            if (catalog.get(context) == null) {
                catalog.put(new Message(context, source, "", "native", 1, 40));
            }
        });
    }

    private static Map<String, String> messages() {
        Map<String, String> values = new LinkedHashMap<>();
        values.put("title", "MATCH HISTORY");
        values.put("details", "MATCH DETAILS");
        values.put("back", "Back");
        values.put("empty", "No matches recorded.");
        values.put("clear", "Clear History");
        values.put("clear_prompt", "Delete all saved matches?");
        values.put("hint", "Left/Right: Filter  Select: Details");
        values.put("return_hint", "Select or Back to return");
        values.put("filter_all", "ALL");
        values.put("filter_versus", "VERSUS");
        values.put("filter_coop", "CO-OP");
        values.put("versus", "Versus");
        values.put("coop", "Co-op");
        values.put("victory", "VICTORY");
        values.put("defeat", "DEFEAT");
        values.put("draw", "DRAW");
        values.put("cleared", "CLEARED");
        values.put("failed", "FAILED");
        values.put("disconnected", "DISCONNECTED");
        values.put("date", "Date");
        values.put("mode", "Mode");
        values.put("result", "Result");
        values.put("score", "Score");
        values.put("opponent", "Opponent");
        values.put("mission", "Mission");
        values.put("time", "Time");
        values.put("rank", "Rank");
        values.put("kills", "Kills");
        values.put("damage", "Damage");
        values.put("downs", "Downs");
        values.put("revives", "Revives");
        values.put("friendly_fire", "Friendly Fire");
        values.put("on", "On");
        values.put("off", "Off");
        values.put("yes", "Yes");
        values.put("no", "No");
        return Map.copyOf(values);
    }
}
