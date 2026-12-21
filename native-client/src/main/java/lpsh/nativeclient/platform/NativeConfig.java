package lpsh.nativeclient.platform;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.google.gson.annotations.SerializedName;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.security.SecureRandom;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

public record NativeConfig(
        int schemaVersion,
        @SerializedName("playerId") String playerID,
        String displayName,
        @SerializedName("serverBaseUrl") String serverBaseURL,
        String locale,
        DisplaySettings display,
        InputSettings input,
        ModSettings mods,
        OnlineSettings online,
        TestingSettings testing,
        AdvancedSettings advanced) {
    public static final int CURRENT_SCHEMA = 10;
    private static final String ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    private static final Gson JSON = new GsonBuilder().setPrettyPrinting().create();
    private static final DateTimeFormatter BACKUP_TIME = DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss");

    public static NativeConfig load() throws IOException {
        return load(path());
    }

    public static NativeConfig loadProfile(String profile) throws IOException {
        return load(path(profile));
    }

    public static void configureProfile(String[] arguments) {
        for (String argument : arguments) {
            if (argument.startsWith("--profile=")) {
                String profile = argument.substring("--profile=".length())
                        .replaceAll("[^A-Za-z0-9_-]", "");
                if (!profile.isBlank()) {
                    System.setProperty("lpsh.profile", profile);
                }
            }
        }
    }

    static NativeConfig load(Path path) throws IOException {
        NativeConfig parsed = null;
        if (Files.isRegularFile(path)) {
            try {
                String source = Files.readString(path, StandardCharsets.UTF_8);
                parsed = JSON.fromJson(migrateJson(source), NativeConfig.class);
            } catch (RuntimeException exception) {
                Path backup = path.resolveSibling(path.getFileName() + ".invalid-"
                        + BACKUP_TIME.format(LocalDateTime.now()) + ".bak");
                Files.copy(path, backup, StandardCopyOption.REPLACE_EXISTING);
            }
        }
        NativeConfig normalized = normalize(parsed);
        if (parsed == null || parsed.testing == null) {
            TestingSettings imported = importLegacyTesting(path);
            if (imported != null) {
                normalized = normalized.withTesting(imported);
            }
        }
        normalized.save(path);
        return normalized;
    }

    private static TestingSettings importLegacyTesting(Path nativePath) {
        Path legacy = nativePath.resolveSibling("config.json");
        if (!Files.isRegularFile(legacy)) {
            return null;
        }
        try {
            JsonObject root = JsonParser.parseString(
                    Files.readString(legacy, StandardCharsets.UTF_8)).getAsJsonObject();
            if (!root.has("testing") || !root.get("testing").isJsonObject()) {
                return null;
            }
            return TestingSettings.normalize(JSON.fromJson(
                    root.getAsJsonObject("testing"), TestingSettings.class));
        } catch (IOException | RuntimeException ignored) {
            return null;
        }
    }

    private static JsonObject migrateJson(String source) {
        JsonObject root = JsonParser.parseString(source).getAsJsonObject();
        int schema = root.has("schemaVersion") ? root.get("schemaVersion").getAsInt() : 0;
        if (schema >= CURRENT_SCHEMA) {
            return root;
        }
        if (schema < 5) {
            if (root.has("display") && root.get("display").isJsonObject()) {
                JsonObject display = root.getAsJsonObject("display");
                String legacyFilter = display.has("filter")
                        ? display.get("filter").getAsString() : "nearest";
                display.addProperty("textureFilter", "nearest");
                display.addProperty("hudFilter",
                        "nearest".equalsIgnoreCase(legacyFilter) ? "nearest" : "linear");
                display.addProperty("msaa", 4);
                display.addProperty("sharpenStrength",
                        "sharp".equalsIgnoreCase(legacyFilter) ? 25 : 0);
                display.addProperty("customFrameRate", 60);
            }
            if (root.has("online") && root.get("online").isJsonObject()) {
                JsonObject online = root.getAsJsonObject("online");
                String legacyMode = online.has("matchMode")
                        ? online.get("matchMode").getAsString() : "offline";
                String mode = "offline".equalsIgnoreCase(legacyMode) ? "offline"
                        : "join".equalsIgnoreCase(legacyMode) ? "join" : "host";
                online.addProperty("mode", mode);
                online.addProperty("gameMode", "versus");
                online.addProperty("address", "127.0.0.1");
                online.addProperty("port", 27020);
                online.addProperty("friendlyFire", false);
            }
        }
        if (schema < 7 && root.has("input") && root.get("input").isJsonObject()) {
            JsonObject input = root.getAsJsonObject("input");
            if (!input.has("controlScheme")) input.addProperty("controlScheme", "type-a");
            if (input.has("gamepadBindings") && input.get("gamepadBindings").isJsonObject()) {
                JsonObject bindings = input.getAsJsonObject("gamepadBindings");
                if (legacyControllerDefaults(bindings)) {
                    recommendedLandscapeTypeA(bindings);
                }
            }
        }
        if (schema < 8 && root.has("input") && root.get("input").isJsonObject()) {
            JsonObject input = root.getAsJsonObject("input");
            migrateBackButtonDefaults(input);
            if (input.has("controllerProfiles")
                    && input.get("controllerProfiles").isJsonObject()) {
                for (var profile : input.getAsJsonObject("controllerProfiles").entrySet()) {
                    if (profile.getValue().isJsonObject()) {
                        migrateBackButtonDefaults(profile.getValue().getAsJsonObject());
                    }
                }
            }
        }
        root.remove("relayUrl");
        root.addProperty("schemaVersion", CURRENT_SCHEMA);
        return root;
    }

    private static boolean legacyControllerDefaults(JsonObject bindings) {
        return jsonText(bindings, "SELECT").equals("A")
                && jsonText(bindings, "CLEAR").equals("START")
                && jsonText(bindings, "SOFT_1").equals("BACK")
                && jsonText(bindings, "SOFT_2").equals("B")
                && jsonText(bindings, "DIGIT_0").equals("RIGHT_TRIGGER")
                && jsonText(bindings, "DIGIT_5").equals("GUIDE")
                && jsonText(bindings, "DIGIT_6").equals("LEFT_TRIGGER")
                && jsonText(bindings, "DIGIT_7").equals("Y")
                && jsonText(bindings, "DIGIT_8").equals("X")
                && jsonText(bindings, "DIGIT_9").equals("RIGHT_BUMPER")
                && jsonText(bindings, "ASTERISK").equals("LEFT_BUMPER");
    }

    private static String jsonText(JsonObject object, String name) {
        return object.has(name) ? object.get(name).getAsString().toUpperCase() : "";
    }

    private static void recommendedLandscapeTypeA(JsonObject bindings) {
        bindings.addProperty("SELECT", "CROSS|START");
        bindings.addProperty("CLEAR", "TOUCHPAD");
        bindings.addProperty("SOFT_1", "L3|SELECT");
        bindings.addProperty("SOFT_2", "CIRCLE");
        bindings.addProperty("DIGIT_0", "R2");
        bindings.addProperty("DIGIT_5", "R1");
        bindings.addProperty("DIGIT_6", "L2");
        bindings.addProperty("DIGIT_7", "TRIANGLE");
        bindings.addProperty("DIGIT_8", "SQUARE");
        bindings.addProperty("DIGIT_9", "GUIDE");
        bindings.addProperty("ASTERISK", "L1");
        bindings.addProperty("POUND", "R3");
    }

    private static void migrateBackButtonDefaults(JsonObject inputOrProfile) {
        if (!inputOrProfile.has("gamepadBindings")
                || !inputOrProfile.get("gamepadBindings").isJsonObject()) {
            return;
        }
        JsonObject bindings = inputOrProfile.getAsJsonObject("gamepadBindings");
        if (landscapeTypeABackDefaults(bindings)) {
            bindings.addProperty("CLEAR", "TOUCHPAD");
            bindings.addProperty("SOFT_1", "L3|SELECT");
        }
    }

    private static boolean landscapeTypeABackDefaults(JsonObject bindings) {
        String soft1 = jsonText(bindings, "SOFT_1");
        return jsonText(bindings, "SELECT").equals("CROSS|START")
                && jsonText(bindings, "CLEAR").equals("SELECT")
                && (soft1.equals("L3") || soft1.equals("LEFT_THUMB"))
                && jsonText(bindings, "SOFT_2").equals("CIRCLE")
                && jsonText(bindings, "DIGIT_0").equals("R2")
                && jsonText(bindings, "DIGIT_5").equals("R1")
                && jsonText(bindings, "DIGIT_6").equals("L2")
                && jsonText(bindings, "DIGIT_7").equals("TRIANGLE")
                && jsonText(bindings, "DIGIT_8").equals("SQUARE")
                && jsonText(bindings, "DIGIT_9").equals("GUIDE")
                && jsonText(bindings, "ASTERISK").equals("L1")
                && (jsonText(bindings, "POUND").equals("R3")
                    || jsonText(bindings, "POUND").equals("RIGHT_THUMB"));
    }

    public static NativeConfig defaults() {
        String id = newPlayerID();
        return new NativeConfig(CURRENT_SCHEMA, id, "PLAYER" + id.substring(6),
                "http://127.0.0.1:8080", "en-US",
                DisplaySettings.defaults(), InputSettings.defaults(),
                ModSettings.defaults(), OnlineSettings.defaults(), TestingSettings.defaults(),
                AdvancedSettings.defaults());
    }

    public NativeConfig withDisplay(DisplaySettings value) {
        return normalize(new NativeConfig(CURRENT_SCHEMA, playerID, displayName, serverBaseURL,
                locale, value, input, mods, online, testing, advanced));
    }

    public NativeConfig withInput(InputSettings value) {
        return normalize(new NativeConfig(CURRENT_SCHEMA, playerID, displayName, serverBaseURL,
                locale, display, value, mods, online, testing, advanced));
    }

    public NativeConfig withMods(ModSettings value) {
        return normalize(new NativeConfig(CURRENT_SCHEMA, playerID, displayName, serverBaseURL,
                locale, display, input, value, online, testing, advanced));
    }

    public NativeConfig withOnline(OnlineSettings value) {
        return normalize(new NativeConfig(CURRENT_SCHEMA, playerID, displayName, serverBaseURL,
                locale, display, input, mods, value, testing, advanced));
    }

    public NativeConfig withNetwork(String server, OnlineSettings value) {
        return normalize(new NativeConfig(CURRENT_SCHEMA, playerID, displayName, server,
                locale, display, input, mods, value, testing, advanced));
    }

    public NativeConfig withTesting(TestingSettings value) {
        return normalize(new NativeConfig(CURRENT_SCHEMA, playerID, displayName, serverBaseURL,
                locale, display, input, mods, online, value, advanced));
    }

    public NativeConfig withAdvanced(AdvancedSettings value) {
        return normalize(new NativeConfig(CURRENT_SCHEMA, playerID, displayName, serverBaseURL,
                locale, display, input, mods, online, testing, value));
    }

    public void save() throws IOException {
        save(path());
    }

    public void saveProfile(String profile) throws IOException {
        save(path(profile));
    }

    void save(Path path) throws IOException {
        Files.createDirectories(path.toAbsolutePath().getParent());
        Path temporary = path.resolveSibling(path.getFileName() + ".tmp");
        Files.writeString(temporary, JSON.toJson(this) + System.lineSeparator(), StandardCharsets.UTF_8);
        try {
            Files.move(temporary, path, StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
        } catch (AtomicMoveNotSupportedException exception) {
            Files.move(temporary, path, StandardCopyOption.REPLACE_EXISTING);
        }
    }

    public static Path path() {
        String profile = System.getProperty("lpsh.profile", "").trim();
        return path(profile);
    }

    public static Path path(String profile) {
        String appData = System.getenv("APPDATA");
        Path root = Path.of(appData == null || appData.isBlank() ? "." : appData,
                "LostPlanetSH");
        if (profile.isBlank()) {
            return root.resolve("config.json");
        }
        String safeProfile = profile.replaceAll("[^A-Za-z0-9_-]", "");
        return root.resolve("profiles").resolve(safeProfile).resolve("native-config.json");
    }

    private static NativeConfig normalize(NativeConfig value) {
        NativeConfig fallback = defaults();
        if (value == null) {
            return fallback;
        }
        String id = validID(value.playerID) ? value.playerID : fallback.playerID;
        String name = text(value.displayName, "PLAYER" + id.substring(6));
        InputSettings input = InputSettings.normalize(value.input);
        if (value.schemaVersion < 3) {
            input = migrateInputV3(input);
        }
        return new NativeConfig(CURRENT_SCHEMA, id, name,
                text(value.serverBaseURL, fallback.serverBaseURL),
                text(value.locale, fallback.locale),
                DisplaySettings.normalize(value.display),
                input,
                ModSettings.normalize(value.mods),
                OnlineSettings.normalize(value.online),
                TestingSettings.normalize(value.testing),
                AdvancedSettings.normalize(value.advanced));
    }

    private static InputSettings migrateInputV3(InputSettings input) {
        Map<String, String> keyboard = new LinkedHashMap<>(input.keyboardBindings);
        Map<String, String> gamepad = new LinkedHashMap<>(input.gamepadBindings);
        replaceIfEqual(keyboard, "UP", "UP|W", "UP");
        replaceIfEqual(keyboard, "DOWN", "DOWN|S", "DOWN");
        replaceIfEqual(keyboard, "LEFT", "LEFT|A", "LEFT");
        replaceIfEqual(keyboard, "RIGHT", "RIGHT|D", "RIGHT");
        replaceIfEqual(keyboard, "SOFT_1", "F1|Q", "F1|A");
        replaceIfEqual(keyboard, "SOFT_2", "F2|E", "F2|S");
        replaceIfEqual(gamepad, "CLEAR", "B", "START");
        replaceIfEqual(gamepad, "SOFT_1", "LEFT_BUMPER", "BACK");
        replaceIfEqual(gamepad, "SOFT_2", "RIGHT_BUMPER", "B");
        return new InputSettings(input.controllerEnabled, input.selectedController,
                input.controlScheme, input.deadZone, input.vibrationStrength, Map.copyOf(keyboard),
                Map.copyOf(gamepad), input.controllerProfiles);
    }

    private static void replaceIfEqual(Map<String, String> values, String key,
                                       String oldValue, String newValue) {
        if (oldValue.equalsIgnoreCase(values.get(key))) {
            values.put(key, newValue);
        }
    }

    private static boolean validID(String value) {
        return value != null && value.matches("[A-Za-z0-9]{12}");
    }

    private static String text(String value, String fallback) {
        return value == null || value.isBlank() ? fallback : value.trim();
    }

    private static String newPlayerID() {
        SecureRandom random = new SecureRandom();
        StringBuilder result = new StringBuilder(12);
        for (int index = 0; index < 12; index++) {
            result.append(ALPHABET.charAt(random.nextInt(ALPHABET.length())));
        }
        return result.toString();
    }

    public record DisplaySettings(
            String orientation,
            String windowMode,
            int width,
            int height,
            double renderScale,
            String textureFilter,
            String hudFilter,
            int msaa,
            int sharpenStrength,
            float fov,
            String frameRate,
            int customFrameRate,
            int monitor,
            boolean vsync) {
        public DisplaySettings(String orientation, String windowMode, int width, int height,
                               double renderScale, String filter, float fov, String frameRate,
                               int monitor, boolean vsync) {
            this(orientation, windowMode, width, height, renderScale,
                    "nearest", "nearest".equalsIgnoreCase(filter) ? "nearest" : "linear",
                    4, "sharp".equalsIgnoreCase(filter) ? 25 : 0,
                    fov, frameRate, 60, monitor, vsync);
        }

        /**
         * Compatibility accessor for native code written before display schema 5.
         */
        public String filter() {
            return hudFilter;
        }

        public static DisplaySettings defaults() {
            return new DisplaySettings("landscape-left", "windowed", 854, 480,
                    1.0d, "nearest", "nearest", 4, 25,
                    56.0f, "original", 20, 0, true);
        }

        static DisplaySettings normalize(DisplaySettings value) {
            DisplaySettings fallback = defaults();
            if (value == null) {
                return fallback;
            }
            String requestedOrientation = text(value.orientation, fallback.orientation);
            String orientation = switch (requestedOrientation) {
                case "portrait", "landscape-left", "landscape-right" -> requestedOrientation;
                default -> fallback.orientation;
            };
            String requestedMode = text(value.windowMode, fallback.windowMode);
            String mode = switch (requestedMode) {
                case "windowed", "borderless", "fullscreen" -> requestedMode;
                default -> fallback.windowMode;
            };
            String requestedTextureFilter = text(value.textureFilter,
                    fallback.textureFilter).toLowerCase();
            String textureFilter = switch (requestedTextureFilter) {
                case "nearest", "bilinear" -> requestedTextureFilter;
                case "linear" -> "bilinear";
                default -> fallback.textureFilter;
            };
            String requestedHudFilter = text(value.hudFilter, fallback.hudFilter).toLowerCase();
            String hudFilter = switch (requestedHudFilter) {
                case "nearest", "linear" -> requestedHudFilter;
                default -> fallback.hudFilter;
            };
            int msaa = switch (value.msaa) {
                case 0, 2, 4, 8 -> value.msaa;
                default -> fallback.msaa;
            };
            return new DisplaySettings(orientation, mode,
                    positive(value.width, fallback.width),
                    positive(value.height, fallback.height),
                    Math.rint(clamp(value.renderScale, 1d, 4d, fallback.renderScale)),
                    textureFilter, hudFilter, msaa,
                    clamp(value.sharpenStrength, 0, 100, fallback.sharpenStrength),
                    (float) clamp(value.fov, 40d, 120d, fallback.fov), "original", 20,
                    Math.max(0, value.monitor), value.vsync);
        }
    }

    public record InputSettings(
            boolean controllerEnabled,
            String selectedController,
            String controlScheme,
            double deadZone,
            double vibrationStrength,
            Map<String, String> keyboardBindings,
            Map<String, String> gamepadBindings,
            Map<String, ControllerProfile> controllerProfiles) {
        public static InputSettings defaults() {
            Map<String, String> keyboard = new LinkedHashMap<>();
            keyboard.put("UP", "UP");
            keyboard.put("DOWN", "DOWN");
            keyboard.put("LEFT", "LEFT");
            keyboard.put("RIGHT", "RIGHT");
            keyboard.put("SELECT", "ENTER|SPACE|Z");
            keyboard.put("CLEAR", "ESCAPE|BACKSPACE|X");
            keyboard.put("SOFT_1", "F1|A");
            keyboard.put("SOFT_2", "F2|S");
            keyboard.put("DIGIT_0", "0|KP_0");
            keyboard.put("DIGIT_1", "1|KP_1");
            keyboard.put("DIGIT_2", "2|KP_2");
            keyboard.put("DIGIT_3", "3|KP_3");
            keyboard.put("DIGIT_4", "4|KP_4");
            keyboard.put("DIGIT_5", "5|KP_5");
            keyboard.put("DIGIT_6", "6|KP_6");
            keyboard.put("DIGIT_7", "7|KP_7");
            keyboard.put("DIGIT_8", "8|KP_8");
            keyboard.put("DIGIT_9", "9|KP_9");
            keyboard.put("ASTERISK", "*|KP_MULTIPLY");
            keyboard.put("POUND", "#|KP_DIVIDE");
            Map<String, String> gamepad = new LinkedHashMap<>();
            gamepad.put("UP", "DPAD_UP|LEFT_Y_NEGATIVE");
            gamepad.put("DOWN", "DPAD_DOWN|LEFT_Y_POSITIVE");
            gamepad.put("LEFT", "DPAD_LEFT|LEFT_X_NEGATIVE");
            gamepad.put("RIGHT", "DPAD_RIGHT|LEFT_X_POSITIVE");
            gamepad.put("SELECT", "CROSS|START");
            gamepad.put("CLEAR", "TOUCHPAD");
            gamepad.put("SOFT_1", "L3|SELECT");
            gamepad.put("SOFT_2", "CIRCLE");
            // Landscape-left Type A action-oriented controller layout.
            gamepad.put("DIGIT_0", "R2");
            gamepad.put("DIGIT_1", "RIGHT_Y_NEGATIVE");
            gamepad.put("DIGIT_2", "RIGHT_Y_POSITIVE");
            gamepad.put("DIGIT_3", "RIGHT_X_NEGATIVE");
            gamepad.put("DIGIT_4", "RIGHT_X_POSITIVE");
            gamepad.put("DIGIT_5", "R1");
            gamepad.put("DIGIT_6", "L2");
            gamepad.put("DIGIT_7", "TRIANGLE");
            gamepad.put("DIGIT_8", "SQUARE");
            gamepad.put("DIGIT_9", "GUIDE");
            gamepad.put("ASTERISK", "L1");
            gamepad.put("POUND", "RIGHT_THUMB");
            return new InputSettings(true, "auto", "type-a", 0.20d, 1.0d,
                    keyboard, gamepad, Map.of());
        }

        static InputSettings normalize(InputSettings value) {
            InputSettings fallback = defaults();
            if (value == null) {
                return fallback;
            }
            return new InputSettings(value.controllerEnabled,
                    text(value.selectedController, "auto"),
                    normalizeControlScheme(value.controlScheme),
                    clamp(value.deadZone, 0.0d, 0.9d, fallback.deadZone),
                    clamp(value.vibrationStrength, 0.0d, 1.0d, fallback.vibrationStrength),
                    mergeBindings(fallback.keyboardBindings, value.keyboardBindings),
                    mergeBindings(fallback.gamepadBindings, value.gamepadBindings),
                    normalizeProfiles(value.controllerProfiles, fallback.gamepadBindings));
        }

        private static String normalizeControlScheme(String value) {
            return "type-b".equalsIgnoreCase(text(value, "type-a"))
                    ? "type-b" : "type-a";
        }

        private static Map<String, String> mergeBindings(Map<String, String> defaults,
                                                          Map<String, String> values) {
            Map<String, String> result = new LinkedHashMap<>(defaults);
            if (values != null) {
                values.forEach((key, binding) -> {
                    if (key != null && binding != null && !binding.isBlank()) {
                        result.put(key.trim().toUpperCase(), binding.trim().toUpperCase());
                    }
                });
            }
            return Map.copyOf(result);
        }

        private static Map<String, ControllerProfile> normalizeProfiles(
                Map<String, ControllerProfile> values, Map<String, String> fallbackBindings) {
            if (values == null || values.isEmpty()) {
                return Map.of();
            }
            Map<String, ControllerProfile> result = new LinkedHashMap<>();
            values.forEach((key, profile) -> {
                if (key != null && !key.isBlank() && profile != null) {
                    result.put(key.trim(), new ControllerProfile(
                            clamp(profile.deadZone, 0.0d, 0.9d, 0.2d),
                            clamp(profile.vibrationStrength, 0.0d, 1.0d, 1.0d),
                            mergeBindings(fallbackBindings, profile.gamepadBindings)));
                }
            });
            return Map.copyOf(result);
        }
    }

    public record ControllerProfile(
            double deadZone,
            double vibrationStrength,
            Map<String, String> gamepadBindings) {
    }

    public record ModSettings(List<String> enabledTexturePacks) {
        public static ModSettings defaults() {
            return new ModSettings(List.of());
        }

        static ModSettings normalize(ModSettings value) {
            if (value == null || value.enabledTexturePacks == null) {
                return defaults();
            }
            return new ModSettings(value.enabledTexturePacks.stream()
                    .filter(item -> item != null && !item.isBlank())
                    .map(String::trim).distinct().toList());
        }
    }

    public record OnlineSettings(
            String mode,
            String gameMode,
            String address,
            int port,
            boolean friendlyFire) {
        public OnlineSettings(String legacyMatchMode, String ignoredRoomCode) {
            this("offline".equalsIgnoreCase(legacyMatchMode) ? "offline"
                            : "join".equalsIgnoreCase(legacyMatchMode) ? "join" : "host",
                    "versus", "127.0.0.1", 27020, false);
        }

        public String matchMode() {
            return mode;
        }

        public String roomCode() {
            return "";
        }

        public static OnlineSettings defaults() {
            return new OnlineSettings("offline", "versus", "127.0.0.1", 27020, false);
        }

        static OnlineSettings normalize(OnlineSettings value) {
            if (value == null) {
                return defaults();
            }
            String requestedMode = text(value.mode, "offline").toLowerCase();
            String mode = switch (requestedMode) {
                case "offline", "host", "join" -> requestedMode;
                case "quick", "create" -> "host";
                default -> "offline";
            };
            String requestedGameMode = text(value.gameMode, "versus").toLowerCase();
            String gameMode = "coop".equals(requestedGameMode) ? "coop" : "versus";
            String address = text(value.address, "127.0.0.1");
            int port = clamp(value.port, 1, 65535, 27020);
            return new OnlineSettings(mode, gameMode, address, port, value.friendlyFire);
        }
    }

    public record TestingSettings(
            List<Boolean> missionAvailability,
            List<Integer> missionRanks,
            boolean invincibility,
            boolean unlimitedTeng,
            boolean unlimitedAmmo) {
        public static final int MISSION_COUNT = 36;

        public static TestingSettings defaults() {
            return new TestingSettings(java.util.Collections.nCopies(MISSION_COUNT, true),
                    java.util.Collections.nCopies(MISSION_COUNT, 0),
                    false, false, false);
        }

        static TestingSettings normalize(TestingSettings value) {
            TestingSettings fallback = defaults();
            if (value == null) {
                return fallback;
            }
            List<Boolean> availability = new java.util.ArrayList<>(MISSION_COUNT);
            List<Integer> ranks = new java.util.ArrayList<>(MISSION_COUNT);
            for (int index = 0; index < MISSION_COUNT; index++) {
                Boolean available = value.missionAvailability != null
                        && index < value.missionAvailability.size()
                        ? value.missionAvailability.get(index) : fallback.missionAvailability.get(index);
                Integer rank = value.missionRanks != null && index < value.missionRanks.size()
                        ? value.missionRanks.get(index) : fallback.missionRanks.get(index);
                availability.add(index == 0 || Boolean.TRUE.equals(available));
                ranks.add(rank == null ? 0 : Math.max(0, Math.min(4, rank)));
            }
            // The save format stores one contiguous unlocked prefix.
            boolean locked = false;
            for (int index = 1; index < availability.size(); index++) {
                locked |= !availability.get(index);
                if (locked) availability.set(index, false);
            }
            return new TestingSettings(List.copyOf(availability), List.copyOf(ranks),
                    value.invincibility, value.unlimitedTeng, value.unlimitedAmmo);
        }
    }

    public record AdvancedSettings(
            String preferredGpu,
            boolean safeMode,
            boolean diagnostics,
            boolean debugMenu) {
        public static AdvancedSettings defaults() {
            return new AdvancedSettings("auto", false, true, false);
        }

        static AdvancedSettings normalize(AdvancedSettings value) {
            if (value == null) {
                return defaults();
            }
            return new AdvancedSettings(text(value.preferredGpu, "auto"),
                    value.safeMode, value.diagnostics, value.debugMenu);
        }
    }

    private static int clamp(int value, int minimum, int maximum, int fallback) {
        return value < minimum || value > maximum ? fallback : value;
    }

    private static int positive(int value, int fallback) {
        return value > 0 ? value : fallback;
    }

    private static double clamp(double value, double minimum, double maximum, double fallback) {
        return Double.isFinite(value) && value >= minimum && value <= maximum ? value : fallback;
    }
}
