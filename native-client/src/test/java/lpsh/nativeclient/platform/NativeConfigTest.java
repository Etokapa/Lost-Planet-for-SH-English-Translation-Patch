package lpsh.nativeclient.platform;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.nio.file.Files;
import java.nio.file.Path;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

class NativeConfigTest {
    @TempDir
    Path temporary;

    @Test
    void migratesLegacyConfigToLandscapeWithoutChangingIdentity() throws Exception {
        Path path = temporary.resolve("config.json");
        Files.writeString(path, """
                {
                  "playerId": "ABCDEF234567",
                  "displayName": "TESTER",
                  "serverBaseUrl": "https://example.invalid",
                  "relayUrl": "wss://example.invalid/v1/relay",
                  "locale": "en-US"
                }
                """);

        NativeConfig config = NativeConfig.load(path);

        assertEquals(NativeConfig.CURRENT_SCHEMA, config.schemaVersion());
        assertEquals("ABCDEF234567", config.playerID());
        assertEquals("landscape-left", config.display().orientation());
        assertEquals(854, config.display().width());
        assertEquals(480, config.display().height());
        assertTrue(Files.readString(path).contains(
                "\"schemaVersion\": " + NativeConfig.CURRENT_SCHEMA));
        assertTrue(!Files.readString(path).contains("relayUrl"));
    }

    @Test
    void exposesAllPhoneKeysAndFov120() {
        NativeConfig config = NativeConfig.defaults().withDisplay(
                new NativeConfig.DisplaySettings("landscape-left", "windowed", 854, 480,
                        4, "bilinear", "nearest", 8, 50,
                        120, "144", 240, 0, true));

        for (int digit = 0; digit <= 9; digit++) {
            assertTrue(config.input().keyboardBindings().containsKey("DIGIT_" + digit));
            assertTrue(config.input().gamepadBindings().containsKey("DIGIT_" + digit));
        }
        assertTrue(config.input().keyboardBindings().containsKey("ASTERISK"));
        assertTrue(config.input().keyboardBindings().containsKey("POUND"));
        assertEquals("type-a", config.input().controlScheme());
        assertEquals("R2", config.input().gamepadBindings().get("DIGIT_0"));
        assertEquals("L2", config.input().gamepadBindings().get("DIGIT_6"));
        assertEquals("L1", config.input().gamepadBindings().get("ASTERISK"));
        assertEquals("R1", config.input().gamepadBindings().get("DIGIT_5"));
        assertEquals("TRIANGLE", config.input().gamepadBindings().get("DIGIT_7"));
        assertEquals("CIRCLE", config.input().gamepadBindings().get("SOFT_2"));
        assertEquals("SQUARE", config.input().gamepadBindings().get("DIGIT_8"));
        assertEquals("CROSS|START", config.input().gamepadBindings().get("SELECT"));
        assertEquals("TOUCHPAD", config.input().gamepadBindings().get("CLEAR"));
        assertEquals("L3|SELECT", config.input().gamepadBindings().get("SOFT_1"));
        assertEquals(120, config.display().fov());
        assertEquals("bilinear", config.display().textureFilter());
        assertEquals("nearest", config.display().hudFilter());
        assertEquals(8, config.display().msaa());
        assertEquals("original", config.display().frameRate());
        assertEquals(20, config.display().customFrameRate());
    }

    @Test
    void preservesAnExplicitOrientationAcrossRoundTrips() throws Exception {
        Path path = temporary.resolve("config.json");
        NativeConfig original = NativeConfig.defaults().withDisplay(
                new NativeConfig.DisplaySettings("portrait", "windowed", 480, 854,
                        1, "bilinear", "linear", 4, 25,
                        72, "30", 60, 0, true));
        original.save(path);

        NativeConfig loaded = NativeConfig.load(path);

        assertEquals("portrait", loaded.display().orientation());
        assertEquals(72, loaded.display().fov());
        assertEquals("linear", loaded.display().hudFilter());
    }

    @Test
    void schemaSixMigratesOnlyTheFormerDefaultControllerLayout() throws Exception {
        Path oldDefaults = temporary.resolve("config-v6-defaults.json");
        Files.writeString(oldDefaults, """
                {
                  "schemaVersion": 6,
                  "input": {
                    "controllerEnabled": true,
                    "selectedController": "auto",
                    "deadZone": 0.2,
                    "vibrationStrength": 1.0,
                    "gamepadBindings": {
                      "SELECT": "A", "CLEAR": "START",
                      "SOFT_1": "BACK", "SOFT_2": "B",
                      "DIGIT_0": "RIGHT_TRIGGER", "DIGIT_5": "GUIDE",
                      "DIGIT_6": "LEFT_TRIGGER", "DIGIT_7": "Y",
                      "DIGIT_8": "X", "DIGIT_9": "RIGHT_BUMPER",
                      "ASTERISK": "LEFT_BUMPER"
                    }
                  }
                }
                """);

        NativeConfig migrated = NativeConfig.load(oldDefaults);

        assertEquals("type-a", migrated.input().controlScheme());
        assertEquals("CROSS|START", migrated.input().gamepadBindings().get("SELECT"));
        assertEquals("R2", migrated.input().gamepadBindings().get("DIGIT_0"));
        assertEquals("L1", migrated.input().gamepadBindings().get("ASTERISK"));
        assertEquals("TOUCHPAD", migrated.input().gamepadBindings().get("CLEAR"));
        assertEquals("L3|SELECT", migrated.input().gamepadBindings().get("SOFT_1"));

        Path customized = temporary.resolve("config-v6-custom.json");
        Files.writeString(customized, Files.readString(oldDefaults)
                .replace("\"schemaVersion\": 7", "\"schemaVersion\": 6")
                .replace("\"CROSS|START\"", "\"A|START\""));

        NativeConfig preserved = NativeConfig.load(customized);

        assertEquals("A|START", preserved.input().gamepadBindings().get("SELECT"));
    }

    @Test
    void schemaSevenMovesBackFromPhoneClearToLeftSoftKey() throws Exception {
        Path path = temporary.resolve("config-v7.json");
        NativeConfig oldDefaults = NativeConfig.defaults();
        var bindings = new java.util.LinkedHashMap<>(oldDefaults.input().gamepadBindings());
        bindings.put("CLEAR", "SELECT");
        bindings.put("SOFT_1", "L3");
        NativeConfig oldConfig = new NativeConfig(7, oldDefaults.playerID(),
                oldDefaults.displayName(), oldDefaults.serverBaseURL(), oldDefaults.locale(),
                oldDefaults.display(), new NativeConfig.InputSettings(true, "auto", "type-a",
                0.2, 1.0, oldDefaults.input().keyboardBindings(), bindings,
                oldDefaults.input().controllerProfiles()), oldDefaults.mods(),
                oldDefaults.online(), oldDefaults.testing(), oldDefaults.advanced());
        Files.writeString(path, new com.google.gson.Gson().toJson(oldConfig));

        NativeConfig migrated = NativeConfig.load(path);

        assertEquals("TOUCHPAD", migrated.input().gamepadBindings().get("CLEAR"));
        assertEquals("L3|SELECT", migrated.input().gamepadBindings().get("SOFT_1"));
    }

    @Test
    void migratesSchemaFourDisplayAndRoomModeOnce() throws Exception {
        Path path = temporary.resolve("config-v4.json");
        Files.writeString(path, """
                {
                  "schemaVersion": 4,
                  "playerId": "ABCDEF234567",
                  "display": {
                    "orientation": "landscape-left",
                    "windowMode": "windowed",
                    "width": 1920,
                    "height": 1080,
                    "renderScale": 4,
                    "filter": "sharp",
                    "fov": 90,
                    "frameRate": "60",
                    "monitor": 0,
                    "vsync": true
                  },
                  "online": {"matchMode": "create", "roomCode": "ABC234"}
                }
                """);

        NativeConfig loaded = NativeConfig.load(path);

        assertEquals(4, loaded.display().msaa());
        assertEquals(25, loaded.display().sharpenStrength());
        assertEquals("linear", loaded.display().hudFilter());
        assertEquals("host", loaded.online().mode());
        assertEquals(27020, loaded.online().port());
    }

    @Test
    void schemaFiveMigrationOnlyRemovesRelayUrl() throws Exception {
        Path path = temporary.resolve("config-v5.json");
        Files.writeString(path, """
                {
                  "schemaVersion": 5,
                  "playerId": "ABCDEF234567",
                  "relayUrl": "wss://example.invalid/v1/relay",
                  "display": {
                    "orientation": "portrait",
                    "windowMode": "fullscreen",
                    "width": 2560,
                    "height": 1440,
                    "renderScale": 3,
                    "textureFilter": "bilinear",
                    "hudFilter": "linear",
                    "msaa": 8,
                    "sharpenStrength": 70,
                    "fov": 110,
                    "frameRate": "custom",
                    "customFrameRate": 165,
                    "monitor": 1,
                    "vsync": false
                  },
                  "online": {
                    "mode": "join",
                    "gameMode": "coop",
                    "address": "192.0.2.10",
                    "port": 28000,
                    "friendlyFire": true
                  }
                }
                """);

        NativeConfig loaded = NativeConfig.load(path);

        assertEquals("portrait", loaded.display().orientation());
        assertEquals(2560, loaded.display().width());
        assertEquals(3, loaded.display().renderScale());
        assertEquals(8, loaded.display().msaa());
        assertEquals("original", loaded.display().frameRate());
        assertEquals(20, loaded.display().customFrameRate());
        assertEquals("join", loaded.online().mode());
        assertEquals("coop", loaded.online().gameMode());
        assertEquals("192.0.2.10", loaded.online().address());
        assertEquals(28000, loaded.online().port());
        assertTrue(loaded.online().friendlyFire());
        assertTrue(!Files.readString(path).contains("relayUrl"));
    }
}
