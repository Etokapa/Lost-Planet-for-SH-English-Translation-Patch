package lpsh.nativeclient.settings;

import lpsh.nativeclient.assets.RgbaImage;
import lpsh.nativeclient.input.InputAction;
import lpsh.nativeclient.input.BindingValidator;
import lpsh.nativeclient.input.InputFrame;
import lpsh.nativeclient.mods.TexturePackManager;
import lpsh.nativeclient.platform.NativeConfig;

import java.awt.BasicStroke;
import java.awt.Color;
import java.awt.Font;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.image.BufferedImage;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

public final class InGameSettingsOverlay {
    private static final String[] ORIENTATIONS = {"landscape-left", "landscape-right", "portrait"};
    private static final String[] WINDOW_MODES = {"windowed", "borderless", "fullscreen"};
    private static final int[][] RESOLUTIONS = {
            {854, 480}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}
    };
    private static final double[] RENDER_SCALES = {1.0d, 2.0d, 3.0d, 4.0d};
    private static final String[] TEXTURE_FILTERS = {"nearest", "bilinear"};
    private static final String[] HUD_FILTERS = {"nearest", "linear"};
    private static final int[] MSAA_MODES = {0, 2, 4, 8};
    private static final int MAX_VISIBLE_ROWS = 13;
    private static final String[] MAIN_LABELS = {
            "Orientation", "Window Mode", "Resolution", "Internal Render Scale",
            "3D Texture Filter", "HUD Filter", "MSAA", "Sharpen Strength",
            "Field of View (Default: 56)", "Input Device",
            "Control Scheme", "Controller Dead Zone", "Vibration Strength", "Control Remapping",
            "Texture Packs", "Save and Close"
    };

    private NativeConfig config;
    private boolean visible;
    private Page page = Page.MAIN;
    private int selection;
    private long revision;
    private String notice = "F10 opens or closes Native Options";

    public InGameSettingsOverlay(NativeConfig config) {
        this.config = config;
    }

    public NativeConfig config() {
        return config;
    }

    public void updateConfig(NativeConfig value) {
        config = value;
        revision++;
    }

    public boolean visible() {
        return visible;
    }

    public long revision() {
        return revision;
    }

    public void toggle() {
        visible = !visible;
        page = Page.MAIN;
        selection = 0;
        revision++;
    }

    public boolean process(InputFrame input) {
        if (!visible) {
            return false;
        }
        int count = itemCount();
        if (input.pressed(InputAction.UP)) {
            selection = Math.floorMod(selection - 1, count);
            revision++;
        }
        if (input.pressed(InputAction.DOWN)) {
            selection = Math.floorMod(selection + 1, count);
            revision++;
        }
        int direction = input.pressed(InputAction.LEFT) ? -1
                : input.pressed(InputAction.RIGHT) ? 1 : 0;
        boolean changed = false;
        if (direction != 0) {
            changed = adjust(direction);
        }
        if (input.pressed(InputAction.SELECT)) {
            changed |= activate();
        }
        if (input.pressed(InputAction.CLEAR)) {
            if (page == Page.MAIN) {
                visible = false;
            } else {
                page = Page.MAIN;
                selection = 0;
            }
            revision++;
        }
        if (changed) {
            revision++;
        }
        return changed;
    }

    public RgbaImage render(RgbaImage source) {
        if (!visible) {
            return source;
        }
        BufferedImage image = new BufferedImage(source.width(), source.height(), BufferedImage.TYPE_INT_ARGB);
        image.setRGB(0, 0, source.width(), source.height(), source.pixels(), 0, source.width());
        Graphics2D graphics = image.createGraphics();
        try {
            graphics.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
            int margin = Math.max(26, source.width() / 16);
            int x = margin;
            int y = 24;
            int width = source.width() - margin * 2;
            int height = source.height() - 48;
            graphics.setColor(new Color(5, 10, 20, 232));
            graphics.fillRoundRect(x, y, width, height, 22, 22);
            graphics.setColor(new Color(211, 93, 10));
            graphics.setStroke(new BasicStroke(3f));
            graphics.drawRoundRect(x, y, width, height, 22, 22);
            graphics.setFont(new Font(Font.SANS_SERIF, Font.BOLD, 25));
            graphics.setColor(Color.WHITE);
            graphics.drawString(title(), x + 24, y + 38);
            List<String> labels = labels();
            int rowStep = Math.min(32, Math.max(18, (height - 116) / Math.max(1, labels.size())));
            int fontSize = rowStep < 25 ? 13 : 18;
            graphics.setFont(new Font(Font.SANS_SERIF, Font.PLAIN, fontSize));
            int rowY = y + 72;
            List<String> values = values();
            int visibleSelection = selection - pageStart();
            for (int index = 0; index < labels.size(); index++) {
                if (index == visibleSelection) {
                    graphics.setColor(new Color(211, 93, 10, 190));
                    graphics.fillRoundRect(x + 14, rowY - rowStep + 6, width - 28,
                            rowStep - 3, 8, 8);
                }
                graphics.setColor(Color.WHITE);
                graphics.drawString(labels.get(index), x + 28, rowY);
                String value = values.get(index);
                int valueWidth = graphics.getFontMetrics().stringWidth(value);
                graphics.drawString(value, x + width - 28 - valueWidth, rowY);
                rowY += rowStep;
            }
            graphics.setFont(new Font(Font.SANS_SERIF, Font.PLAIN, 14));
            graphics.setColor(new Color(205, 210, 220));
            graphics.drawString(notice, x + 24, y + height - 18);
        } finally {
            graphics.dispose();
        }
        return new RgbaImage(source.width(), source.height(),
                image.getRGB(0, 0, source.width(), source.height(), null, 0, source.width()));
    }

    private int itemCount() {
        return switch (page) {
            case MAIN -> MAIN_LABELS.length;
            case CONTROLS -> InputAction.values().length * 2 + 1;
            case TEXTURES -> TexturePackManager.discover().size() + 1;
        };
    }

    private boolean adjust(int direction) {
        return switch (page) {
            case MAIN -> adjustMain(direction);
            case CONTROLS -> adjustControl(direction);
            case TEXTURES -> toggleTexture();
        };
    }

    private boolean activate() {
        if (page == Page.MAIN) {
            if (selection == 13) {
                page = Page.CONTROLS;
                selection = 0;
                revision++;
                return false;
            }
            if (selection == 14) {
                page = Page.TEXTURES;
                selection = 0;
                revision++;
                return false;
            }
            if (selection == 15) {
                visible = false;
                revision++;
                return false;
            }
            return adjustMain(1);
        }
        if (selection == itemCount() - 1) {
            page = Page.MAIN;
            selection = 0;
            revision++;
            return false;
        }
        return page == Page.TEXTURES ? toggleTexture() : adjustControl(1);
    }

    private boolean adjustMain(int direction) {
        NativeConfig.DisplaySettings display = config.display();
        NativeConfig.InputSettings input = config.input();
        switch (selection) {
            case 0 -> display = new NativeConfig.DisplaySettings(
                    cycle(ORIENTATIONS, display.orientation(), direction),
                    display.windowMode(), display.width(), display.height(), display.renderScale(),
                    display.textureFilter(), display.hudFilter(), display.msaa(),
                    display.sharpenStrength(), display.fov(), display.frameRate(),
                    display.customFrameRate(), display.monitor(), display.vsync());
            case 1 -> display = new NativeConfig.DisplaySettings(display.orientation(),
                    cycle(WINDOW_MODES, display.windowMode(), direction),
                    display.width(), display.height(), display.renderScale(),
                    display.textureFilter(), display.hudFilter(), display.msaa(),
                    display.sharpenStrength(), display.fov(), display.frameRate(),
                    display.customFrameRate(), display.monitor(), display.vsync());
            case 2 -> {
                int current = resolutionIndex(display.width(), display.height());
                int[] resolution = RESOLUTIONS[Math.floorMod(current + direction, RESOLUTIONS.length)];
                display = new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                        resolution[0], resolution[1], display.renderScale(),
                        display.textureFilter(), display.hudFilter(), display.msaa(),
                        display.sharpenStrength(), display.fov(), display.frameRate(),
                        display.customFrameRate(), display.monitor(), display.vsync());
            }
            case 3 -> display = new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                    display.width(), display.height(),
                    cycle(RENDER_SCALES, display.renderScale(), direction),
                    display.textureFilter(), display.hudFilter(), display.msaa(),
                    display.sharpenStrength(), display.fov(), display.frameRate(),
                    display.customFrameRate(), display.monitor(), display.vsync());
            case 4 -> display = new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                    display.width(), display.height(), display.renderScale(),
                    cycle(TEXTURE_FILTERS, display.textureFilter(), direction),
                    display.hudFilter(), display.msaa(), display.sharpenStrength(),
                    display.fov(), display.frameRate(), display.customFrameRate(),
                    display.monitor(), display.vsync());
            case 5 -> display = new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                    display.width(), display.height(), display.renderScale(),
                    display.textureFilter(), cycle(HUD_FILTERS, display.hudFilter(), direction),
                    display.msaa(), display.sharpenStrength(), display.fov(),
                    display.frameRate(), display.customFrameRate(), display.monitor(), display.vsync());
            case 6 -> display = new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                    display.width(), display.height(), display.renderScale(),
                    display.textureFilter(), display.hudFilter(),
                    cycle(MSAA_MODES, display.msaa(), direction),
                    display.sharpenStrength(), display.fov(), display.frameRate(),
                    display.customFrameRate(), display.monitor(), display.vsync());
            case 7 -> display = new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                    display.width(), display.height(), display.renderScale(),
                    display.textureFilter(), display.hudFilter(), display.msaa(),
                    Math.max(0, Math.min(100, display.sharpenStrength() + direction * 5)),
                    display.fov(), display.frameRate(), display.customFrameRate(),
                    display.monitor(), display.vsync());
            case 8 -> display = new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                    display.width(), display.height(), display.renderScale(),
                    display.textureFilter(), display.hudFilter(), display.msaa(),
                    display.sharpenStrength(),
                    Math.max(40, Math.min(120, display.fov() + direction * 2)),
                    display.frameRate(), display.customFrameRate(), display.monitor(), display.vsync());
            case 9 -> input = new NativeConfig.InputSettings(!input.controllerEnabled(),
                    input.selectedController(), input.controlScheme(),
                    input.deadZone(), input.vibrationStrength(),
                    input.keyboardBindings(), input.gamepadBindings(), input.controllerProfiles());
            case 10 -> input = new NativeConfig.InputSettings(input.controllerEnabled(),
                    input.selectedController(), "type-a".equals(input.controlScheme())
                    ? "type-b" : "type-a", input.deadZone(),
                    input.vibrationStrength(), input.keyboardBindings(), input.gamepadBindings(),
                    input.controllerProfiles());
            case 11 -> input = new NativeConfig.InputSettings(input.controllerEnabled(),
                    input.selectedController(), input.controlScheme(),
                    clamp(input.deadZone() + direction * 0.05, 0, 0.9),
                    input.vibrationStrength(), input.keyboardBindings(), input.gamepadBindings(),
                    input.controllerProfiles());
            case 12 -> input = new NativeConfig.InputSettings(input.controllerEnabled(),
                    input.selectedController(), input.controlScheme(), input.deadZone(),
                    clamp(input.vibrationStrength() + direction * 0.1, 0, 1),
                    input.keyboardBindings(), input.gamepadBindings(), input.controllerProfiles());
            default -> {
                return false;
            }
        }
        config = config.withDisplay(display).withInput(input);
        notice = selection == 0 ? "Orientation and HUD mode applied live"
                : selection == 8 ? "FOV applies to gameplay cameras"
                : "Setting applied";
        return true;
    }

    private boolean adjustControl(int direction) {
        if (selection >= InputAction.values().length * 2) {
            return false;
        }
        InputAction action = InputAction.values()[selection / 2];
        boolean gamepad = (selection & 1) == 1;
        NativeConfig.InputSettings input = config.input();
        Map<String, String> keyboard = new LinkedHashMap<>(input.keyboardBindings());
        Map<String, String> pads = new LinkedHashMap<>(input.gamepadBindings());
        Map<String, String> target = gamepad ? pads : keyboard;
        String[] choices = gamepad ? gamepadChoices(action) : keyboardChoices(action);
        target.put(action.name(), cycle(choices, target.get(action.name()), direction));
        NativeConfig.InputSettings candidate = new NativeConfig.InputSettings(input.controllerEnabled(),
                input.selectedController(), input.controlScheme(),
                input.deadZone(), input.vibrationStrength(),
                keyboard, pads, input.controllerProfiles());
        List<String> conflicts = BindingValidator.conflicts(candidate);
        if (!conflicts.isEmpty()) {
            notice = "Binding rejected: " + conflicts.getFirst();
            return false;
        }
        config = config.withInput(candidate);
        notice = "Binding applied immediately";
        return true;
    }

    private boolean toggleTexture() {
        List<TexturePackManager.TexturePack> packs = TexturePackManager.discover();
        if (selection >= packs.size()) {
            return false;
        }
        String id = packs.get(selection).id();
        List<String> enabled = new ArrayList<>(config.mods().enabledTexturePacks());
        if (!enabled.remove(id)) {
            enabled.add(id);
        }
        config = config.withMods(new NativeConfig.ModSettings(enabled));
        notice = "Texture pack changes apply after restarting the game";
        return true;
    }

    private String title() {
        return switch (page) {
            case MAIN -> "NATIVE OPTIONS";
            case CONTROLS -> "CONTROL REMAPPING";
            case TEXTURES -> "TEXTURE PACKS";
        };
    }

    private List<String> labels() {
        if (page == Page.MAIN) {
            return List.of(MAIN_LABELS);
        }
        if (page == Page.TEXTURES) {
            List<String> result = new ArrayList<>();
            TexturePackManager.discover().forEach(pack -> result.add(pack.name()));
            result.add("Back");
            return result;
        }
        List<String> result = new ArrayList<>();
        for (InputAction action : InputAction.values()) {
            result.add(action.displayName() + " Keyboard");
            result.add(action.displayName() + " Controller");
        }
        result.add("Back");
        return visibleSlice(result);
    }

    private List<String> values() {
        if (page == Page.MAIN) {
            NativeConfig.DisplaySettings display = config.display();
            NativeConfig.InputSettings input = config.input();
            return List.of(display.orientation(), display.windowMode(),
                    display.width() + "x" + display.height(),
                    format(display.renderScale()) + "x", display.textureFilter(),
                    display.hudFilter(), display.msaa() == 0 ? "Off" : display.msaa() + "x",
                    display.sharpenStrength() + "%",
                    Math.round(display.fov()) + " degrees",
                    input.controllerEnabled() ? "Controller" : "Keyboard",
                    "type-b".equals(input.controlScheme()) ? "Type B" : "Type A",
                    format(input.deadZone()), Math.round(input.vibrationStrength() * 100) + "%",
                    "Open", "Open", "");
        }
        if (page == Page.TEXTURES) {
            List<String> result = new ArrayList<>();
            TexturePackManager.discover().forEach(pack -> result.add(
                    config.mods().enabledTexturePacks().contains(pack.id()) ? "Enabled" : "Disabled"));
            result.add("");
            return result;
        }
        List<String> result = new ArrayList<>();
        for (InputAction action : InputAction.values()) {
            result.add(config.input().keyboardBindings().get(action.name()));
            result.add(config.input().gamepadBindings().get(action.name()));
        }
        result.add("");
        return visibleSlice(result);
    }

    private static String cycle(String[] values, String current, int direction) {
        int index = 0;
        for (int candidate = 0; candidate < values.length; candidate++) {
            if (values[candidate].equalsIgnoreCase(current)) {
                index = candidate;
                break;
            }
        }
        return values[Math.floorMod(index + direction, values.length)];
    }

    private static String[] keyboardChoices(InputAction action) {
        return switch (action) {
            case UP -> new String[]{"UP", "W", "I"};
            case DOWN -> new String[]{"DOWN", "K", "G"};
            case LEFT -> new String[]{"LEFT", "J", "F"};
            case RIGHT -> new String[]{"RIGHT", "D", "H"};
            case SELECT -> new String[]{"ENTER|SPACE|Z", "C", "V"};
            case CLEAR -> new String[]{"ESCAPE|BACKSPACE|X", "N", "M"};
            case SOFT_1 -> new String[]{"F1|A", "Q", "U"};
            case SOFT_2 -> new String[]{"F2|S", "E", "O"};
            case DIGIT_0 -> new String[]{"0|KP_0", "0", "KP_0"};
            case DIGIT_1 -> new String[]{"1|KP_1", "1", "KP_1"};
            case DIGIT_2 -> new String[]{"2|KP_2", "2", "KP_2"};
            case DIGIT_3 -> new String[]{"3|KP_3", "3", "KP_3"};
            case DIGIT_4 -> new String[]{"4|KP_4", "4", "KP_4"};
            case DIGIT_5 -> new String[]{"5|KP_5", "5", "KP_5"};
            case DIGIT_6 -> new String[]{"6|KP_6", "6", "KP_6"};
            case DIGIT_7 -> new String[]{"7|KP_7", "7", "KP_7"};
            case DIGIT_8 -> new String[]{"8|KP_8", "8", "KP_8"};
            case DIGIT_9 -> new String[]{"9|KP_9", "9", "KP_9"};
            case ASTERISK -> new String[]{"*|KP_MULTIPLY", "*", "KP_MULTIPLY"};
            case POUND -> new String[]{"#|KP_DIVIDE", "#", "KP_DIVIDE"};
        };
    }

    private static String[] gamepadChoices(InputAction action) {
        return switch (action) {
            case UP -> new String[]{"DPAD_UP|LEFT_Y_NEGATIVE", "DPAD_UP", "LEFT_Y_NEGATIVE"};
            case DOWN -> new String[]{"DPAD_DOWN|LEFT_Y_POSITIVE", "DPAD_DOWN", "LEFT_Y_POSITIVE"};
            case LEFT -> new String[]{"DPAD_LEFT|LEFT_X_NEGATIVE", "DPAD_LEFT", "LEFT_X_NEGATIVE"};
            case RIGHT -> new String[]{"DPAD_RIGHT|LEFT_X_POSITIVE", "DPAD_RIGHT", "LEFT_X_POSITIVE"};
            case SELECT -> new String[]{"A", "X", "RIGHT_THUMB"};
            case CLEAR -> new String[]{"START", "LEFT_THUMB"};
            case SOFT_1 -> new String[]{"BACK", "LEFT_BUMPER"};
            case SOFT_2 -> new String[]{"B", "RIGHT_BUMPER"};
            case DIGIT_0 -> new String[]{"RIGHT_TRIGGER", "RIGHT_BUMPER"};
            case DIGIT_1 -> new String[]{"RIGHT_Y_NEGATIVE", "LEFT_THUMB"};
            case DIGIT_2 -> new String[]{"RIGHT_Y_POSITIVE", "DPAD_DOWN"};
            case DIGIT_3 -> new String[]{"RIGHT_X_NEGATIVE", "DPAD_LEFT"};
            case DIGIT_4 -> new String[]{"RIGHT_X_POSITIVE", "DPAD_RIGHT"};
            case DIGIT_5 -> new String[]{"GUIDE", "LEFT_THUMB"};
            case DIGIT_6 -> new String[]{"LEFT_TRIGGER", "LEFT_BUMPER"};
            case DIGIT_7 -> new String[]{"Y", "RIGHT_Y_NEGATIVE"};
            case DIGIT_8 -> new String[]{"X", "RIGHT_Y_POSITIVE"};
            case DIGIT_9 -> new String[]{"RIGHT_BUMPER", "RIGHT_X_POSITIVE"};
            case ASTERISK -> new String[]{"LEFT_BUMPER", "RIGHT_X_NEGATIVE"};
            case POUND -> new String[]{"RIGHT_THUMB", "LEFT_THUMB"};
        };
    }

    private int pageStart() {
        if (page == Page.MAIN || itemCount() <= MAX_VISIBLE_ROWS) {
            return 0;
        }
        return Math.max(0, Math.min(selection - MAX_VISIBLE_ROWS / 2,
                itemCount() - MAX_VISIBLE_ROWS));
    }

    private <T> List<T> visibleSlice(List<T> values) {
        int start = pageStart();
        return values.subList(start, Math.min(values.size(), start + MAX_VISIBLE_ROWS));
    }

    private static double cycle(double[] values, double current, int direction) {
        int index = 0;
        for (int candidate = 0; candidate < values.length; candidate++) {
            if (Math.abs(values[candidate] - current) < 0.001) {
                index = candidate;
                break;
            }
        }
        return values[Math.floorMod(index + direction, values.length)];
    }

    private static int cycle(int[] values, int current, int direction) {
        int index = 0;
        for (int candidate = 0; candidate < values.length; candidate++) {
            if (values[candidate] == current) {
                index = candidate;
                break;
            }
        }
        return values[Math.floorMod(index + direction, values.length)];
    }

    private static int resolutionIndex(int width, int height) {
        for (int index = 0; index < RESOLUTIONS.length; index++) {
            if (RESOLUTIONS[index][0] == width && RESOLUTIONS[index][1] == height) {
                return index;
            }
        }
        return 0;
    }

    private static double clamp(double value, double minimum, double maximum) {
        return Math.max(minimum, Math.min(maximum, value));
    }

    private static String format(double value) {
        return String.format(java.util.Locale.ROOT, "%.2f", value);
    }

    private enum Page {
        MAIN,
        CONTROLS,
        TEXTURES
    }
}
