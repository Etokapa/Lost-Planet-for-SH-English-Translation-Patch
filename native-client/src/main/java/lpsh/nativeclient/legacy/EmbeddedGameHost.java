package lpsh.nativeclient.legacy;

import com.nttdocomo.ui.Display;
import com.nttdocomo.ui.Frame;
import lpsh.nativeclient.assets.RgbaImage;
import lpsh.nativeclient.core.coop.CoopGameBridge;
import lpsh.nativeclient.input.InputFrame;
import lpsh.nativeclient.input.NativeInput;
import lpsh.nativeclient.input.ControllerRumble;
import lpsh.nativeclient.mods.TexturePackManager;
import lpsh.nativeclient.online.DirectOnlineClient;
import lpsh.nativeclient.online.DirectPeerPing;
import lpsh.nativeclient.platform.DiagnosticLog;
import lpsh.nativeclient.platform.NativeConfig;
import lpsh.nativeclient.settings.RuntimeTuning;
import opendoja.host.DoJaRuntime;
import opendoja.host.JamLauncher;
import opendoja.host.OpenDoJaLaunchArgs;
import opendoja.host.OpenDoJaLog;
import opendoja.g3d.HardwareFrameBridge;

import java.awt.Color;
import java.awt.Font;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.image.BufferedImage;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.PrintStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;

/**
 * Runs the complete recovered game while the native host owns presentation,
 * input, packaging, configuration, and the window.
 */
public final class EmbeddedGameHost implements AutoCloseable {
    public static final int LANDSCAPE_WIDTH = 854;
    public static final int LANDSCAPE_HEIGHT = 480;
    public static final int PORTRAIT_WIDTH = 480;
    public static final int PORTRAIT_HEIGHT = 854;

    private final DiagnosticLog log;
    private final ControllerRumble rumble = ControllerRumble.open();
    private final NativeInput input;
    private DoJaRuntime runtime;
    private ClassLoader gameLoader;
    private Path scratchpad;
    private String orientation;
    private String controlScheme;
    private double renderScale;
    private String scalingFilter;
    private int configuredWidth;
    private int configuredHeight;
    private int configuredMsaa;
    private String textureFilter;
    private String matchMode = "offline";
    private String gameMode = "versus";
    private String directHost = "";
    private int directPort = DirectOnlineClient.DEFAULT_PORT;
    private DirectPeerPing peerPing;
    private long sourceSequence = Long.MIN_VALUE;
    private long frameSequence;
    private int visiblePixels;
    private int loggedFramebufferWidth;
    private int loggedFramebufferHeight;
    private String loggedBridgeStatus = "";
    private String loggedRumbleError = "";
    private RgbaImage frame;

    private EmbeddedGameHost(NativeConfig config, DiagnosticLog log) {
        this.log = log;
        this.input = new NativeInput(config.input(), log, rumble);
        this.orientation = config.display().orientation();
        this.controlScheme = config.input().controlScheme();
        this.renderScale = config.display().renderScale();
        this.scalingFilter = config.display().hudFilter();
        this.configuredWidth = config.display().width();
        this.configuredHeight = config.display().height();
        this.configuredMsaa = config.display().msaa();
        this.textureFilter = config.display().textureFilter();
        this.frame = loadingFrame(orientation, 1.0d);
    }

    public static EmbeddedGameHost launch(NativeConfig config, DiagnosticLog log) throws Exception {
        EmbeddedGameHost host = new EmbeddedGameHost(config, log);
        host.start(config);
        return host;
    }

    public long frameSequence() {
        refreshFrame();
        return frameSequence;
    }

    public RgbaImage frame() {
        refreshFrame();
        return frame;
    }

    public boolean hasVisibleContent() {
        refreshFrame();
        return visiblePixels > 64;
    }

    public String status() {
        DoJaRuntime active = runtime;
        String state = active == null ? "STARTING"
                : active.getCurrentFrame() == null ? "LOADING" : "RUNNING";
        if ("offline".equals(matchMode)) {
            return state;
        }
        String label = "coop".equals(gameMode) ? "CO-OP"
                : gameMode.toUpperCase(java.util.Locale.ROOT);
        String networkState = label + " "
                + matchMode.toUpperCase(java.util.Locale.ROOT);
        return "coop".equals(gameMode)
                ? networkState + CoopGameBridge.statusSuffix()
                : networkState;
    }

    public double peerPingMillis() {
        if ("coop".equals(gameMode)) {
            return CoopGameBridge.peerPingMillis();
        }
        DirectPeerPing active = peerPing;
        return active == null ? Double.NaN : active.pingMillis();
    }

    public InputFrame pollInput(long window, boolean dispatchToGame) {
        InputFrame frame = input.poll(window);
        DoJaRuntime active = runtime;
        if (active != null) {
            CoopGameBridge.setInput(frame);
            input.dispatch(active, CoopGameBridge.filterGameInput(frame), orientation,
                    dispatchToGame && !CoopGameBridge.localIncapacitated());
            boolean vibrating = com.nttdocomo.ui.PhoneSystem.getAttribute(
                    com.nttdocomo.ui.PhoneSystem.DEV_VIBRATOR)
                    == com.nttdocomo.ui.PhoneSystem.ATTR_VIBRATOR_ON;
            if (!rumble.set(vibrating && input.activeJoystick() >= 0,
                    input.vibrationStrength())) {
                String error = rumble.error();
                if (!error.equals(loggedRumbleError)) {
                    loggedRumbleError = error;
                    log.write("Controller vibration unavailable: " + error);
                }
            } else {
                loggedRumbleError = "";
            }
        }
        return frame;
    }

    public void updateSettings(NativeConfig config) {
        input.updateSettings(config.input());
        RuntimeTuning.setFov(config.display().fov());
        boolean inputLayoutChanged = !controlScheme.equals(config.input().controlScheme());
        controlScheme = config.input().controlScheme();
        if (!orientation.equals(config.display().orientation())
                || Math.abs(renderScale - config.display().renderScale()) > 0.001
                || !scalingFilter.equals(config.display().hudFilter())
                || configuredWidth != config.display().width()
                || configuredHeight != config.display().height()
                || configuredMsaa != config.display().msaa()
                || !textureFilter.equals(config.display().textureFilter())) {
            orientation = config.display().orientation();
            renderScale = config.display().renderScale();
            scalingFilter = config.display().hudFilter();
            configuredWidth = config.display().width();
            configuredHeight = config.display().height();
            configuredMsaa = config.display().msaa();
            textureFilter = config.display().textureFilter();
            configureHardwareRenderer(config.display());
            sourceSequence = Long.MIN_VALUE;
            loggedFramebufferWidth = 0;
            loggedFramebufferHeight = 0;
            loggedBridgeStatus = "";
            applyLiveScreenMode();
            if (scratchpad != null) {
                try {
                    NativeSaveMigrator.applyOptions(scratchpad, orientation, controlScheme);
                } catch (IOException exception) {
                    log.write("Could not persist native screen mode: " + exception.getMessage());
                }
            }
        } else if (inputLayoutChanged && scratchpad != null) {
            try {
                NativeSaveMigrator.applyOptions(scratchpad, orientation, controlScheme);
            } catch (IOException exception) {
                log.write("Could not persist native control scheme: " + exception.getMessage());
            }
        }
    }

    private void start(NativeConfig config) throws Exception {
        RuntimeTuning.setFov(config.display().fov());
        Path jam = installGameFiles(config);
        prepareOnline(config);
        configureRuntime(config);
        OpenDoJaLog.configure(OpenDoJaLog.Level.INFO);
        OpenDoJaLog.configureSink(message -> log.write("OpenDoJa " + message));
        // The recovered release contains unconditional per-vector println calls in
        // Mgr3d. A GUI jpackage executable has no reader for stdout, so sustained
        // gunfire eventually fills the native pipe and blocks the game thread.
        // Keep this native-host-only; standalone OpenDoJa retains its console.
        System.setOut(new PrintStream(OutputStream.nullOutputStream(), false,
                StandardCharsets.UTF_8));
        log.write("Legacy game stdout disabled to prevent packaged-EXE stalls");
        var application = JamLauncher.launch(jam, false);
        gameLoader = application.getClass().getClassLoader();
        runtime = DoJaRuntime.current();
        if (runtime == null) {
            throw new IllegalStateException("Recovered game did not create a DoJa runtime");
        }
        applyLiveScreenMode();
        log.write("Complete recovered game launched in embedded native host"
                + " viewport=" + runtime.displayWidth() + "x" + runtime.displayHeight()
                + " output=" + configuredOutputWidth() + "x" + configuredOutputHeight()
                + " orientation=" + orientation);
        log.write("3D renderer=hardware MascotCapsule OpenGL internalScale="
                + (int) Math.round(renderScale) + "x OpenGLPresentation=true");
        if (!"offline".equals(matchMode)) {
            log.write("Direct online mode=" + matchMode + " gameMode=" + gameMode
                    + " endpoint=" + directHost + ":" + directPort);
        }
        log.write("Controller vibration backend=" + rumble.backend());
    }

    private Path installGameFiles(NativeConfig config) throws IOException {
        String appData = System.getenv("APPDATA");
        Path root = Path.of(appData == null || appData.isBlank() ? "." : appData,
                "LostPlanetSH", "native-runtime");
        String profile = System.getProperty("lpsh.profile", "").replaceAll("[^A-Za-z0-9_-]", "");
        if (!profile.isBlank()) {
            root = root.resolve(profile);
        }
        Path bin = root.resolve("bin");
        Path sp = root.resolve("sp");
        Files.createDirectories(bin);
        Files.createDirectories(sp);
        copyResource("/game/Lost_Planet.jar", bin.resolve("Lost_Planet.jar"), true);
        copyResource("/game/Lost_Planet.jam", bin.resolve("Lost_Planet.jam"), true);
        copyResource("/game/Lost_Planet.sp", sp.resolve("Lost_Planet.sp"), false);
        Path gameJar = bin.resolve("Lost_Planet.jar");
        NativeGamePatcher.apply(gameJar, log);
        if (!config.advanced().safeMode()) {
            TexturePackManager.apply(gameJar, config.mods().enabledTexturePacks(), log);
        } else {
            log.write("Native safe mode active; texture packs are disabled");
        }
        scratchpad = sp.resolve("Lost_Planet.sp");
        if (NativeSaveMigrator.applyOptions(scratchpad, orientation, controlScheme)) {
            log.write("Native scratchpad options migrated orientation=" + orientation
                    + " controlScheme=" + controlScheme);
        }
        if (NativeSaveMigrator.applyTesting(scratchpad, config.testing())) {
            log.write("Native testing options applied missions="
                    + config.testing().missionAvailability().stream()
                    .takeWhile(Boolean.TRUE::equals).count());
        }
        return bin.resolve("Lost_Planet.jam");
    }

    private static void copyResource(String resource, Path destination, boolean replace) throws IOException {
        if (!replace && Files.isRegularFile(destination)) {
            return;
        }
        try (InputStream input = EmbeddedGameHost.class.getResourceAsStream(resource)) {
            if (input == null) {
                throw new IOException("Packaged game resource is missing: " + resource);
            }
            if (replace) {
                Files.copy(input, destination, StandardCopyOption.REPLACE_EXISTING);
            } else {
                Files.copy(input, destination);
            }
        }
    }

    private void configureRuntime(NativeConfig config) {
        System.setProperty(OpenDoJaLaunchArgs.EMBEDDED_HOST, "true");
        System.setProperty(OpenDoJaLaunchArgs.EXTERNAL_FRAME, "false");
        System.setProperty(OpenDoJaLaunchArgs.DISPLAY_ROTATION, OpenDoJaLaunchArgs.DISPLAY_ROTATION_NONE);
        System.setProperty(OpenDoJaLaunchArgs.LOG_LEVEL, "INFO");
        System.setProperty(OpenDoJaLaunchArgs.MICROEDITION_PLATFORM_OVERRIDE, "SH03A");
        System.setProperty(OpenDoJaLaunchArgs.USER_ID, config.playerID());
        System.setProperty(OpenDoJaLaunchArgs.TERMINAL_ID, config.playerID());
        System.setProperty("lpsh.playerId", config.playerID());
        System.setProperty("lpsh.playerName", config.displayName());
        System.setProperty("lpsh.locale", config.locale());
        System.setProperty(OpenDoJaLaunchArgs.HTTP_OVERRIDE_BASE_URL, config.serverBaseURL());
        System.setProperty(OpenDoJaLaunchArgs.OPEN_GLES_RENDERER, "hardware");
        configureHardwareRenderer(config.display());
        System.setProperty(OpenDoJaLaunchArgs.LPSH_MATCH_MODE,
                "host".equals(matchMode) ? "create" : "join");
        System.setProperty(OpenDoJaLaunchArgs.LPSH_ROOM_CODE, "");
        System.setProperty(OpenDoJaLaunchArgs.STAR_SOCKET_SESSION_TOKEN, "");
        System.setProperty(OpenDoJaLaunchArgs.STAR_SOCKET_DIRECT_HOST, directHost);
        System.setProperty(OpenDoJaLaunchArgs.STAR_SOCKET_DIRECT_PORT,
                Integer.toString(directPort));
        System.setProperty(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING,
                Boolean.toString(!"offline".equals(matchMode)));
        System.setProperty("opendoja.lpsh.debugMenu",
                Boolean.toString(config.advanced().debugMenu()));
        applyTestingProperties(config.testing());
    }

    private void configureHardwareRenderer(NativeConfig.DisplaySettings display) {
        int selectedWidth = "portrait".equals(display.orientation())
                ? Math.min(display.width(), display.height())
                : Math.max(display.width(), display.height());
        int selectedHeight = "portrait".equals(display.orientation())
                ? Math.max(display.width(), display.height())
                : Math.min(display.width(), display.height());
        int rawWidth = "portrait".equals(display.orientation())
                ? selectedWidth : selectedHeight;
        int rawHeight = "portrait".equals(display.orientation())
                ? selectedHeight : selectedWidth;
        System.setProperty(OpenDoJaLaunchArgs.OPEN_GLES_SUPERSAMPLE_SCALE,
                Integer.toString((int) Math.round(display.renderScale())));
        System.setProperty(OpenDoJaLaunchArgs.OPEN_GLES_TARGET_WIDTH,
                Integer.toString(rawWidth));
        System.setProperty(OpenDoJaLaunchArgs.OPEN_GLES_TARGET_HEIGHT,
                Integer.toString(rawHeight));
        int effectiveMsaa = safeOffscreenMsaa(display);
        System.setProperty(OpenDoJaLaunchArgs.OPEN_GLES_MSAA,
                Integer.toString(effectiveMsaa));
        if (effectiveMsaa != display.msaa()) {
            log.write("Native offscreen MSAA limited from " + display.msaa() + "x to "
                    + effectiveMsaa + "x because estimated multisample buffers exceed 192 MiB; "
                    + "render scale remains " + (int) Math.round(display.renderScale()) + "x");
        }
        System.setProperty(OpenDoJaLaunchArgs.OPEN_GLES_TEXTURE_FILTER,
                display.textureFilter());
        System.setProperty(OpenDoJaLaunchArgs.OPEN_GLES_HUD_FILTER,
                display.hudFilter());
    }

    static int safeOffscreenMsaa(NativeConfig.DisplaySettings display) {
        int selectedWidth = "portrait".equals(display.orientation())
                ? Math.min(display.width(), display.height())
                : Math.max(display.width(), display.height());
        int selectedHeight = "portrait".equals(display.orientation())
                ? Math.max(display.width(), display.height())
                : Math.min(display.width(), display.height());
        long scale = Math.max(1, Math.round(display.renderScale()));
        long pixels = (long) selectedWidth * selectedHeight * scale * scale;
        int samples = display.msaa();
        final long bufferBudget = 192L * 1024L * 1024L;
        while (samples > 0 && pixels * Math.max(1, samples) * 8L > bufferBudget) {
            samples = switch (samples) {
                case 8 -> 4;
                case 4 -> 2;
                case 2 -> 0;
                default -> 0;
            };
        }
        return samples;
    }

    private void prepareOnline(NativeConfig config) throws Exception {
        String overrideMode = System.getProperty("lpsh.matchMode", "").trim();
        matchMode = overrideMode.isBlank() ? config.online().mode() : overrideMode;
        String overrideGameMode = System.getProperty("lpsh.directGameMode", "").trim();
        gameMode = overrideGameMode.isBlank() ? config.online().gameMode() : overrideGameMode;
        int configuredPort = Integer.getInteger("lpsh.directPort", config.online().port());
        System.setProperty("lpsh.coop.enabled", "false");
        System.setProperty("lpsh.coop.available", "false");
        if ("offline".equals(matchMode)) {
            return;
        }
        if ("host".equals(matchMode)) {
            DirectOnlineClient.registerHost(gameMode);
            directHost = "127.0.0.1";
            directPort = configuredPort;
        } else if ("join".equals(matchMode)) {
            String overrideAddress = System.getProperty("lpsh.directAddress", "").trim();
            var endpoint = DirectOnlineClient.parseAddress(
                    overrideAddress.isBlank() ? config.online().address() : overrideAddress,
                    configuredPort);
            directHost = endpoint.getHostString();
            directPort = endpoint.getPort();
        } else {
            throw new IllegalArgumentException("Unsupported direct online mode: " + matchMode);
        }
        System.setProperty("lpsh.coop.available",
                Boolean.toString("coop".equals(gameMode)));
        System.setProperty("lpsh.coop.role", matchMode);
        System.setProperty("lpsh.coop.host", directHost);
        System.setProperty("lpsh.coop.port", Integer.toString(directPort));
        System.setProperty("lpsh.coop.friendlyFire",
                Boolean.toString(config.online().friendlyFire()));
        if ("versus".equals(gameMode)) {
            peerPing = new DirectPeerPing(directHost, directPort,
                    "host".equals(matchMode) ? 1 : 2);
        }
    }

    private void applyLiveScreenMode() {
        if (gameLoader == null) {
            return;
        }
        try {
            Class<?> app = Class.forName("AppGB", true, gameLoader);
            app.getField("SCREEN_MODE").setInt(null, screenMode(orientation));
        } catch (ReflectiveOperationException exception) {
            log.write("Could not apply live game screen mode: " + exception.getMessage());
        }
    }

    private static void applyTestingProperties(NativeConfig.TestingSettings testing) {
        System.setProperty(OpenDoJaLaunchArgs.LPSH_INVINCIBILITY,
                Boolean.toString(testing.invincibility()));
        System.setProperty(OpenDoJaLaunchArgs.LPSH_UNLIMITED_TENG,
                Boolean.toString(testing.unlimitedTeng()));
        System.setProperty(OpenDoJaLaunchArgs.LPSH_UNLIMITED_AMMO,
                Boolean.toString(testing.unlimitedAmmo()));
    }

    private void refreshFrame() {
        DoJaRuntime active = runtime;
        if (active == null) {
            return;
        }
        long sequence = active.presentedFrameSequence();
        if (sequence == sourceSequence) {
            return;
        }
        BufferedImage source = active.presentedFrameSnapshot();
        if (source == null) {
            return;
        }
        sourceSequence = sequence;
        HardwareFrameBridge.FramePixels highResolution = HardwareFrameBridge.composePixels(source);
        if ((highResolution.width() != source.getWidth()
                || highResolution.height() != source.getHeight())
                && (loggedFramebufferWidth != highResolution.width()
                || loggedFramebufferHeight != highResolution.height())) {
            loggedFramebufferWidth = highResolution.width();
            loggedFramebufferHeight = highResolution.height();
            log.write("High-resolution 3D framebuffer active="
                    + highResolution.width() + "x" + highResolution.height()
                    + " logical=" + source.getWidth() + "x" + source.getHeight()
                    + " presented=" + configuredOutputWidth() + "x"
                    + configuredOutputHeight());
        }
        frame = orient(highResolution, orientation, scalingFilter);
        visiblePixels = countVisiblePixels(frame);
        frameSequence++;
        if (highResolution.width() == source.getWidth()
                && highResolution.height() == source.getHeight()
                && frameSequence % 100 == 0) {
            String status = HardwareFrameBridge.diagnosticStatus();
            if (!status.equals(loggedBridgeStatus)) {
                loggedBridgeStatus = status;
                log.write("3D framebuffer bridge waiting: " + status
                        + " display=" + source.getWidth() + "x" + source.getHeight());
            }
        }
        if (frameSequence == 1 || (visiblePixels > 64 && frameSequence < 10)) {
            log.write("Recovered frame captured size="
                    + highResolution.width() + "x" + highResolution.height()
                    + " visiblePixels=" + visiblePixels);
        }
    }

    private static int countVisiblePixels(RgbaImage image) {
        int count = 0;
        for (int pixel : image.pixels()) {
            if ((pixel & 0x00ffffff) != 0 && ((pixel >>> 24) & 0xff) != 0) {
                count++;
            }
        }
        return count;
    }

    static RgbaImage orient(BufferedImage source, String orientation) {
        return orient(source, orientation, 1.0d);
    }

    static RgbaImage orient(BufferedImage source, String orientation, double scale) {
        return orient(source, orientation, scale, "nearest");
    }

    static RgbaImage orient(BufferedImage source, String orientation, double scale, String filter) {
        double safeScale = Math.max(0.5d, Math.min(4.0d, scale));
        int baseWidth = "portrait".equals(orientation) ? source.getWidth() : source.getHeight();
        int baseHeight = "portrait".equals(orientation) ? source.getHeight() : source.getWidth();
        BufferedImage oriented = new BufferedImage(baseWidth, baseHeight, BufferedImage.TYPE_INT_ARGB);
        Graphics2D rotate = oriented.createGraphics();
        try {
            if ("landscape-right".equals(orientation)) {
                rotate.translate(baseWidth, 0);
                rotate.rotate(Math.PI / 2d);
            } else if ("landscape-left".equals(orientation)) {
                rotate.translate(0, baseHeight);
                rotate.rotate(-Math.PI / 2d);
            }
            rotate.drawImage(source, 0, 0, null);
        } finally {
            rotate.dispose();
        }
        if ("sharp".equals(filter)) {
            sharpen(oriented);
        }
        int width = Math.max(1, (int) Math.round(baseWidth * safeScale));
        int height = Math.max(1, (int) Math.round(baseHeight * safeScale));
        BufferedImage output = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
        Graphics2D graphics = output.createGraphics();
        try {
            Object interpolation = switch (filter == null ? "" : filter) {
                case "linear" -> RenderingHints.VALUE_INTERPOLATION_BILINEAR;
                case "sharp" -> RenderingHints.VALUE_INTERPOLATION_BILINEAR;
                default -> RenderingHints.VALUE_INTERPOLATION_NEAREST_NEIGHBOR;
            };
            graphics.setRenderingHint(RenderingHints.KEY_INTERPOLATION, interpolation);
            graphics.setRenderingHint(RenderingHints.KEY_RENDERING,
                    RenderingHints.VALUE_RENDER_QUALITY);
            graphics.drawImage(oriented, 0, 0, width, height, null);
        } finally {
            graphics.dispose();
        }
        return new RgbaImage(width, height,
                output.getRGB(0, 0, width, height, null, 0, width));
    }

    static RgbaImage orient(HardwareFrameBridge.FramePixels source,
                            String orientation, String filter) {
        int sourceWidth = source.width();
        int sourceHeight = source.height();
        boolean portrait = "portrait".equals(orientation);
        int width = portrait ? sourceWidth : sourceHeight;
        int height = portrait ? sourceHeight : sourceWidth;
        int[] output = new int[width * height];
        int[] input = source.argb();
        if (portrait) {
            System.arraycopy(input, 0, output, 0, Math.min(input.length, output.length));
        } else if ("landscape-right".equals(orientation)) {
            for (int y = 0; y < sourceHeight; y++) {
                for (int x = 0; x < sourceWidth; x++) {
                    output[x * width + (sourceHeight - 1 - y)] = input[y * sourceWidth + x];
                }
            }
        } else {
            for (int y = 0; y < sourceHeight; y++) {
                for (int x = 0; x < sourceWidth; x++) {
                    output[(sourceWidth - 1 - x) * width + y] = input[y * sourceWidth + x];
                }
            }
        }
        if ("sharp".equals(filter)) {
            output = sharpen(output, width, height);
        }
        return new RgbaImage(width, height, output);
    }

    private static void sharpen(BufferedImage image) {
        int width = image.getWidth();
        int height = image.getHeight();
        if (width < 3 || height < 3) {
            return;
        }
        int[] result = sharpen(image.getRGB(0, 0, width, height, null, 0, width), width, height);
        image.setRGB(0, 0, width, height, result, 0, width);
    }

    private static int[] sharpen(int[] source, int width, int height) {
        int[] result = source.clone();
        for (int y = 1; y < height - 1; y++) {
            int row = y * width;
            for (int x = 1; x < width - 1; x++) {
                int index = row + x;
                int center = source[index];
                int north = source[index - width];
                int south = source[index + width];
                int west = source[index - 1];
                int east = source[index + 1];
                int alpha = center >>> 24;
                int red = sharpenChannel(center >>> 16, north >>> 16, south >>> 16,
                        west >>> 16, east >>> 16);
                int green = sharpenChannel(center >>> 8, north >>> 8, south >>> 8,
                        west >>> 8, east >>> 8);
                int blue = sharpenChannel(center, north, south, west, east);
                result[index] = alpha << 24 | red << 16 | green << 8 | blue;
            }
        }
        return result;
    }

    private static int sharpenChannel(int center, int north, int south,
                                      int west, int east) {
        center &= 0xff;
        int sharpened = (20 * center - (north & 0xff) - (south & 0xff)
                - (west & 0xff) - (east & 0xff) + 8) >> 4;
        return Math.max(0, Math.min(255, sharpened));
    }

    private static RgbaImage loadingFrame(String orientation, double scale) {
        int width = Math.max(1, (int) Math.round(outputWidth(orientation) * scale));
        int height = Math.max(1, (int) Math.round(outputHeight(orientation) * scale));
        BufferedImage image = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
        Graphics2D graphics = image.createGraphics();
        try {
            graphics.setColor(Color.BLACK);
            graphics.fillRect(0, 0, width, height);
            graphics.setColor(new Color(211, 93, 10));
            graphics.fillRect(0, 0, width, 12);
            graphics.fillRect(0, height - 12, width, 12);
            graphics.setFont(new Font(Font.MONOSPACED, Font.BOLD, 24));
            graphics.setColor(Color.WHITE);
            graphics.drawString("LOST PLANET SH", Math.max(24, width / 2 - 104), height / 2 - 12);
            graphics.setFont(new Font(Font.MONOSPACED, Font.PLAIN, 16));
            graphics.drawString("LOADING RECOVERED GAME...", Math.max(24, width / 2 - 132), height / 2 + 20);
        } finally {
            graphics.dispose();
        }
        return new RgbaImage(width, height,
                image.getRGB(0, 0, width, height, null, 0, width));
    }

    public static int outputWidth(String orientation) {
        return "portrait".equals(orientation) ? PORTRAIT_WIDTH : LANDSCAPE_WIDTH;
    }

    public static int outputHeight(String orientation) {
        return "portrait".equals(orientation) ? PORTRAIT_HEIGHT : LANDSCAPE_HEIGHT;
    }

    public static int outputWidth(NativeConfig.DisplaySettings display) {
        return "portrait".equals(display.orientation())
                ? Math.min(display.width(), display.height())
                : Math.max(display.width(), display.height());
    }

    public static int outputHeight(NativeConfig.DisplaySettings display) {
        return "portrait".equals(display.orientation())
                ? Math.max(display.width(), display.height())
                : Math.min(display.width(), display.height());
    }

    private int configuredOutputWidth() {
        return "portrait".equals(orientation)
                ? Math.min(configuredWidth, configuredHeight)
                : Math.max(configuredWidth, configuredHeight);
    }

    private int configuredOutputHeight() {
        return "portrait".equals(orientation)
                ? Math.max(configuredWidth, configuredHeight)
                : Math.min(configuredWidth, configuredHeight);
    }

    public boolean isTerminated() {
        DoJaRuntime active = runtime;
        return active == null || active.isShutdown();
    }

    private static int screenMode(String orientation) {
        return switch (orientation) {
            case "portrait" -> 0;
            case "landscape-right" -> 2;
            default -> 1;
        };
    }

    @Override
    public void close() {
        DirectPeerPing activePing = peerPing;
        peerPing = null;
        if (activePing != null) {
            activePing.close();
        }
        DoJaRuntime active = runtime;
        runtime = null;
        if (active != null) {
            active.shutdown();
        }
        rumble.close();
        input.close();
    }
}
