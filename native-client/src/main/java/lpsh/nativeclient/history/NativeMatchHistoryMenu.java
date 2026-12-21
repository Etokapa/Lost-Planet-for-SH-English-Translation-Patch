package lpsh.nativeclient.history;

import com.nttdocomo.ui.Font;
import com.nttdocomo.ui.Graphics;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.time.Instant;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.WeakHashMap;

public final class NativeMatchHistoryMenu {
    private static final int ONLINE_HISTORY_SCENE = 5;
    private static final int SELECT = 20;
    private static final int BACK = 21;
    private static final int PAGE_SIZE = 9;
    private static final Font UI_FONT = Font.getFont(Font.FACE_SYSTEM, 12);
    private static final String[] FILTERS = {"all", "versus", "coop"};
    private static final DateTimeFormatter DATE =
            DateTimeFormatter.ofPattern("MM/dd HH:mm").withZone(ZoneId.systemDefault());
    private static final Map<Object, MenuState> STATES =
            Collections.synchronizedMap(new WeakHashMap<>());

    private NativeMatchHistoryMenu() {
    }

    public static boolean driveIfOpen(Object onlineMenu) {
        if (!open(onlineMenu)) {
            STATES.remove(onlineMenu);
            return false;
        }
        MenuState state = STATES.computeIfAbsent(onlineMenu, ignored -> loadState());
        setSoftKeys(onlineMenu, MatchHistoryText.get("back", "Back"), null);
        try {
            if (shot(onlineMenu, BACK)) {
                if (state.detail != null || state.confirmClear) {
                    state.detail = null;
                    state.confirmClear = false;
                    return true;
                }
                returnToOnlineMenu(onlineMenu);
                STATES.remove(onlineMenu);
                return false;
            }
            if (state.confirmClear) {
                if (shot(onlineMenu, key(onlineMenu, "key_config_left"))
                        || shot(onlineMenu, key(onlineMenu, "key_config_right"))) {
                    state.clearSelected = !state.clearSelected;
                } else if (shot(onlineMenu, SELECT)) {
                    if (state.clearSelected) {
                        MatchHistoryStore.openProfile().clear();
                        state.reload();
                    }
                    state.confirmClear = false;
                }
                return true;
            }
            if (state.detail != null) {
                if (shot(onlineMenu, SELECT)) state.detail = null;
                return true;
            }
            if (shot(onlineMenu, key(onlineMenu, "key_config_left"))) {
                state.changeFilter(-1);
            } else if (shot(onlineMenu, key(onlineMenu, "key_config_right"))) {
                state.changeFilter(1);
            } else if (shot(onlineMenu, key(onlineMenu, "key_config_up"))) {
                state.move(-1);
            } else if (shot(onlineMenu, key(onlineMenu, "key_config_down"))) {
                state.move(1);
            } else if (shot(onlineMenu, SELECT)) {
                List<MatchRecord> visible = state.visible();
                if (state.cursor == visible.size()) {
                    state.confirmClear = true;
                    state.clearSelected = false;
                } else if (!visible.isEmpty()) {
                    state.detail = visible.get(state.cursor);
                }
            }
        } catch (Exception exception) {
            System.err.println("Match-history input failed: " + exception);
        }
        return true;
    }

    public static boolean drawIfOpen(Object onlineMenu) {
        if (!open(onlineMenu)) return false;
        MenuState state = STATES.computeIfAbsent(onlineMenu, ignored -> loadState());
        try {
            Graphics graphics = graphics(onlineMenu);
            int width = dimension(onlineMenu, "SCRW", 240);
            int height = dimension(onlineMenu, "SCRH", 427);
            graphics.setFont(UI_FONT);
            graphics.setColor(Graphics.getColorOfRGB(0, 0, 0));
            graphics.fillRect(0, 0, width, height);
            graphics.setColor(Graphics.getColorOfRGB(230, 88, 0));
            graphics.drawRect(7, 7, width - 15, height - 15);
            if (state.confirmClear) {
                drawConfirmation(graphics, state, width);
            } else if (state.detail != null) {
                drawDetail(graphics, state.detail, width);
            } else {
                drawList(graphics, state, width, height);
            }
        } catch (Exception exception) {
            System.err.println("Match-history rendering failed: " + exception);
        }
        return true;
    }

    private static void drawList(Graphics graphics, MenuState state, int width, int height) {
        title(graphics, MatchHistoryText.get("title", "MATCH HISTORY"), width, 29);
        String filters = filterName(0) + "   " + filterName(1) + "   " + filterName(2);
        graphics.setColor(Graphics.getColorOfRGB(150, 150, 150));
        centered(graphics, filters, width, 49);
        graphics.setColor(Graphics.getColorOfRGB(255, 204, 0));
        centered(graphics, "[ " + filterName(state.filter) + " ]", width, 66);

        List<MatchRecord> visible = state.visible();
        if (visible.isEmpty()) {
            graphics.setColor(Graphics.getColorOfRGB(220, 220, 220));
            centered(graphics, MatchHistoryText.get("empty", "No matches recorded."), width, 112);
        }
        int first = Math.max(0, Math.min(state.cursor - PAGE_SIZE + 1,
                Math.max(0, visible.size() - PAGE_SIZE)));
        int count = Math.min(PAGE_SIZE, visible.size() - first);
        for (int row = 0; row < count; row++) {
            int index = first + row;
            int y = 82 + row * 31;
            boolean selected = index == state.cursor;
            if (selected) {
                graphics.setColor(Graphics.getColorOfRGB(65, 65, 65));
                graphics.fillRect(13, y - 13, width - 27, 29);
            }
            MatchRecord entry = visible.get(index);
            graphics.setColor(selected ? Graphics.getColorOfRGB(255, 204, 0)
                    : Graphics.getColorOfRGB(255, 255, 255));
            graphics.drawString(truncate(graphics, summary(entry), width - 32), 17, y);
            graphics.setColor(Graphics.getColorOfRGB(160, 160, 160));
            graphics.drawString(truncate(graphics, subSummary(entry), width - 32), 17, y + 14);
        }
        int clearIndex = visible.size();
        int clearY = Math.min(height - 43, 82 + count * 31 + 8);
        boolean clearSelected = state.cursor == clearIndex;
        graphics.setColor(clearSelected ? Graphics.getColorOfRGB(255, 204, 0)
                : Graphics.getColorOfRGB(180, 180, 180));
        centered(graphics, clearSelected ? "> " + MatchHistoryText.get("clear", "Clear History") + " <"
                : MatchHistoryText.get("clear", "Clear History"), width, clearY);
        graphics.setColor(Graphics.getColorOfRGB(120, 120, 120));
        centered(graphics, MatchHistoryText.get("hint", "Left/Right: Filter  Select: Details"),
                width, height - 18);
    }

    private static void drawDetail(Graphics graphics, MatchRecord entry, int width) {
        title(graphics, MatchHistoryText.get("details", "MATCH DETAILS"), width, 29);
        List<String> lines = new ArrayList<>();
        lines.add(label("date", "Date") + ": " + date(entry));
        lines.add(label("mode", "Mode") + ": " + mode(entry));
        lines.add(label("result", "Result") + ": " + outcome(entry));
        if ("versus".equals(entry.mode())) {
            lines.add(label("score", "Score") + ": " + entry.localScore() + " - " + entry.remoteScore());
            lines.add(label("opponent", "Opponent") + ": " + entry.peerName());
        } else {
            lines.add(label("mission", "Mission") + ": " + mission(entry));
            lines.add(label("time", "Time") + ": " + duration(entry.durationTicks()));
            lines.add(label("score", "Score") + ": " + entry.localScore() + "/100");
            lines.add(label("rank", "Rank") + ": " + rank(entry.rank()));
            lines.add(label("kills", "Kills") + ": " + entry.kills());
            lines.add(label("damage", "Damage") + ": " + entry.damageTaken());
            lines.add(label("downs", "Downs") + ": " + entry.downs());
            lines.add(label("revives", "Revives") + ": " + entry.revives());
            lines.add(label("friendly_fire", "Friendly Fire") + ": "
                    + (entry.friendlyFire() ? label("on", "On") : label("off", "Off")));
        }
        graphics.setColor(Graphics.getColorOfRGB(255, 255, 255));
        for (int index = 0; index < lines.size(); index++) {
            graphics.drawString(truncate(graphics, lines.get(index), width - 36),
                    18, 61 + index * 19);
        }
        graphics.setColor(Graphics.getColorOfRGB(120, 120, 120));
        centered(graphics, MatchHistoryText.get("return_hint", "Select or Back to return"),
                width, 397);
    }

    private static void drawConfirmation(Graphics graphics, MenuState state, int width) {
        title(graphics, MatchHistoryText.get("clear", "Clear History"), width, 29);
        graphics.setColor(Graphics.getColorOfRGB(255, 255, 255));
        centered(graphics, MatchHistoryText.get("clear_prompt", "Delete all saved matches?"),
                width, 112);
        String no = label("no", "No");
        String yes = label("yes", "Yes");
        graphics.setColor(Graphics.getColorOfRGB(255, 204, 0));
        centered(graphics, state.clearSelected ? no + "     [ " + yes + " ]"
                : "[ " + no + " ]     " + yes, width, 151);
    }

    private static String summary(MatchRecord entry) {
        return date(entry) + "  " + ("coop".equals(entry.mode()) ? "CO-OP" : "VS")
                + "  " + outcome(entry);
    }

    private static String subSummary(MatchRecord entry) {
        if ("versus".equals(entry.mode())) {
            return entry.localScore() + " - " + entry.remoteScore() + "  " + entry.peerName();
        }
        return mission(entry) + "  " + duration(entry.durationTicks()) + "  " + rank(entry.rank());
    }

    private static String date(MatchRecord entry) {
        try {
            return DATE.format(Instant.parse(entry.endedAtUtc()));
        } catch (Exception ignored) {
            return "--/-- --:--";
        }
    }

    private static String mode(MatchRecord entry) {
        return "coop".equals(entry.mode()) ? label("coop", "Co-op") : label("versus", "Versus");
    }

    private static String outcome(MatchRecord entry) {
        return label(entry.outcome(), entry.outcome().toUpperCase(java.util.Locale.ROOT));
    }

    private static String mission(MatchRecord entry) {
        return "MISSION-" + String.format(java.util.Locale.ROOT, "%02d-%02d",
                entry.area() + 1, entry.mission() + 1);
    }

    private static String duration(int ticks) {
        int seconds = Math.max(0, ticks / 10);
        return String.format(java.util.Locale.ROOT, "%02d:%02d", seconds / 60, seconds % 60);
    }

    private static String rank(int value) {
        return switch (value) {
            case 1 -> "C";
            case 2 -> "B";
            case 3 -> "A";
            case 4 -> "S";
            default -> "-";
        };
    }

    private static String filterName(int filter) {
        return label("filter_" + FILTERS[filter], FILTERS[filter].toUpperCase(java.util.Locale.ROOT));
    }

    private static String label(String key, String fallback) {
        return MatchHistoryText.get(key, fallback);
    }

    private static void title(Graphics graphics, String text, int width, int y) {
        graphics.setColor(Graphics.getColorOfRGB(255, 204, 0));
        centered(graphics, text, width, y);
        graphics.drawLine(14, y + 7, width - 15, y + 7);
    }

    private static void centered(Graphics graphics, String text, int width, int y) {
        graphics.drawString(text, Math.max(4, (width - UI_FONT.stringWidth(text)) / 2), y);
    }

    private static String truncate(Graphics graphics, String value, int width) {
        if (UI_FONT.stringWidth(value) <= width) return value;
        String result = value;
        while (!result.isEmpty() && UI_FONT.stringWidth(result + "...") > width) {
            result = result.substring(0, result.length() - 1);
        }
        return result + "...";
    }

    private static boolean open(Object menu) {
        try {
            return field(menu.getClass(), "S_OnlineScene").getInt(menu) == ONLINE_HISTORY_SCENE;
        } catch (ReflectiveOperationException exception) {
            return false;
        }
    }

    private static Graphics graphics(Object menu) throws ReflectiveOperationException {
        return (Graphics) field(menu.getClass(), "gc").get(null);
    }

    private static int dimension(Object menu, String name, int fallback) {
        try {
            int value = field(menu.getClass(), name).getInt(null);
            return value > 0 ? value : fallback;
        } catch (ReflectiveOperationException exception) {
            return fallback;
        }
    }

    private static boolean shot(Object menu, int key) throws ReflectiveOperationException {
        Class<?> canvas = Class.forName("CanvMain", true, menu.getClass().getClassLoader());
        Method method = canvas.getDeclaredMethod("getPadShot", int.class);
        method.setAccessible(true);
        return (Boolean) method.invoke(null, key);
    }

    private static int key(Object menu, String name) throws ReflectiveOperationException {
        Class<?> app = Class.forName("AppGB", true, menu.getClass().getClassLoader());
        return field(app, name).getInt(null);
    }

    private static void setSoftKeys(Object menu, String left, String right) {
        try {
            Class<?> canvas = Class.forName("CanvMain", true, menu.getClass().getClassLoader());
            Method method = canvas.getDeclaredMethod("setSoftKeyStr", int.class, String.class);
            method.setAccessible(true);
            method.invoke(null, 0, left);
            method.invoke(null, 1, right);
        } catch (ReflectiveOperationException ignored) {
        }
    }

    private static void returnToOnlineMenu(Object menu) throws ReflectiveOperationException {
        setInt(menu, "S_OnlineScene", 0);
        setInt(menu, "TempS_OnlineScene", 0);
        setBoolean(menu, "L_InlineInit", true);
        setBoolean(menu, "OnLineNextScene", false);
    }

    private static void setInt(Object target, String name, int value)
            throws ReflectiveOperationException {
        field(target.getClass(), name).setInt(target, value);
    }

    private static void setBoolean(Object target, String name, boolean value)
            throws ReflectiveOperationException {
        field(target.getClass(), name).setBoolean(target, value);
    }

    private static Field field(Class<?> type, String name) throws NoSuchFieldException {
        Class<?> current = type;
        while (current != null) {
            try {
                Field result = current.getDeclaredField(name);
                result.setAccessible(true);
                return result;
            } catch (NoSuchFieldException ignored) {
                current = current.getSuperclass();
            }
        }
        throw new NoSuchFieldException(name);
    }

    private static MenuState loadState() {
        try {
            return new MenuState(MatchHistoryStore.openProfile().load());
        } catch (Exception exception) {
            System.err.println("Could not load match history: " + exception);
            return new MenuState(List.of());
        }
    }

    private static final class MenuState {
        private List<MatchRecord> all;
        private int filter;
        private int cursor;
        private MatchRecord detail;
        private boolean confirmClear;
        private boolean clearSelected;

        private MenuState(List<MatchRecord> entries) {
            all = entries;
        }

        private List<MatchRecord> visible() {
            if (filter == 0) return all;
            String mode = FILTERS[filter];
            return all.stream().filter(entry -> mode.equals(entry.mode())).toList();
        }

        private void move(int direction) {
            int size = visible().size() + 1;
            cursor = Math.floorMod(cursor + direction, size);
        }

        private void changeFilter(int direction) {
            filter = Math.floorMod(filter + direction, FILTERS.length);
            cursor = 0;
        }

        private void reload() throws Exception {
            all = MatchHistoryStore.openProfile().load();
            cursor = 0;
        }
    }
}
