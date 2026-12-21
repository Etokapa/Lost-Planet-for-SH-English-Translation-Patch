package lpsh.nativeclient;

import lpsh.nativeclient.assets.LegacyAssets;
import lpsh.nativeclient.assets.RgbaImage;
import lpsh.nativeclient.input.InputFrame;
import lpsh.nativeclient.legacy.EmbeddedGameHost;
import lpsh.nativeclient.platform.DiagnosticLog;
import lpsh.nativeclient.platform.NativeConfig;
import lpsh.nativeclient.platform.OpenGLRenderer;
import lpsh.nativeclient.platform.OpenGLStartupException;
import lpsh.nativeclient.settings.InGameSettingsOverlay;
import lpsh.nativeclient.text.LocaleText;
import lpsh.nativeclient.text.LegacyTextRuntime;
import lpsh.nativeclient.text.TextEngine;
import opendoja.g3d.HardwareFrameBridge;
import org.lwjgl.glfw.GLFW;

import javax.swing.JOptionPane;
import java.util.Comparator;
import java.util.Map;
import java.util.concurrent.locks.LockSupport;

public final class Main {
    private static volatile DiagnosticLog activeLog;

    private Main() {}

    public static void main(String[] args) {
        int exitCode = 0;
        try {
            launch(args);
        } catch (Throwable exception) {
            reportLaunchFailure(exception);
            exitCode = 1;
        } finally {
            DiagnosticLog log = activeLog;
            if (log != null) {
                log.writeCritical("SESSION END exitCode=" + exitCode);
            }
        }
        System.exit(exitCode);
    }

    private static void launch(String[] args) throws Exception {
        LegacyTextRuntime.configure();
        NativeConfig.configureProfile(args);
        applyLaunchOverrides(args);
        NativeConfig config = NativeConfig.load();
        DiagnosticLog log = new DiagnosticLog(config.advanced().diagnostics());
        activeLog = log;
        log.writeCritical("SESSION START pid=" + ProcessHandle.current().pid());
        Thread.setDefaultUncaughtExceptionHandler((thread, exception) ->
                log.writeThrowable("UNCAUGHT thread=" + thread.getName(), exception));
        NativeConfig runtimeConfig = config.advanced().safeMode()
                ? config.withDisplay(NativeConfig.DisplaySettings.defaults())
                : config;
        log.write("player=" + config.playerID() + " locale=" + config.locale());
        LegacyAssets assets = LegacyAssets.loadBundled();
        log.write("bundled MLD assets=" + assets.mldNames().size());
        LocaleText locale = LocaleText.load(config.locale());
        log.write("UTF-8 locale entries=" + locale.size());

        try (TextEngine text = new TextEngine()) {
            log.write("FreeType ready; HarfBuzz " + text.harfBuzzVersion());
            run(log, runtimeConfig);
        }
    }

    private static void reportLaunchFailure(Throwable exception) {
        exception.printStackTrace();
        DiagnosticLog log = activeLog;
        if (log != null) {
            log.writeThrowable("FATAL", exception);
        }
        if (Boolean.getBoolean("lpsh.headlessSmoke")) {
            return;
        }
        String detail = exception instanceof OpenGLStartupException
                ? exception.getMessage()
                : exception.getClass().getSimpleName() + ": "
                + String.valueOf(exception.getMessage());
        String logPath = log == null ? "No diagnostic log was created." : "Log: " + log.path();
        JOptionPane.showMessageDialog(null, detail + "\n\n" + logPath,
                "Lost Planet SH — launch failed", JOptionPane.ERROR_MESSAGE);
    }

    private static void run(DiagnosticLog log, NativeConfig config) throws Exception {
        boolean smoke = Boolean.getBoolean("lpsh.headlessSmoke");
        log.write("Frame pacing=original 10 Hz; unchanged frames are not presented");
        try (OpenGLRenderer renderer = new OpenGLRenderer(log, config.display(), config.advanced());
             EmbeddedGameHost game = EmbeddedGameHost.launch(config, log)) {
            InGameSettingsOverlay options = new InGameSettingsOverlay(config);
            boolean previousFullscreen = false;
            boolean previousOptions = false;
            boolean previousFovUp = false;
            boolean previousFovDown = false;
            long frame = 0;
            long rateStart = System.nanoTime();
            long rateFrames = 0;
            long rateGameStart = game.frameSequence();
            boolean stallDumped = false;
            long titleRateStart = rateStart;
            long titleGameStart = rateGameStart;
            double measuredGameRate = 10d;
            while (!renderer.shouldClose() && !game.isTerminated()) {
                renderer.pollEvents();
                boolean optionsKey = GLFW.glfwGetKey(renderer.window(), GLFW.GLFW_KEY_F10) == GLFW.GLFW_PRESS;
                if (optionsKey && !previousOptions) {
                    options.toggle();
                }
                previousOptions = optionsKey;
                boolean fullscreen = GLFW.glfwGetKey(renderer.window(), GLFW.GLFW_KEY_F11) == GLFW.GLFW_PRESS;
                if (fullscreen && !previousFullscreen) {
                    renderer.toggleFullscreen();
                }
                previousFullscreen = fullscreen;
                boolean fovUp = GLFW.glfwGetKey(renderer.window(), GLFW.GLFW_KEY_PAGE_UP)
                        == GLFW.GLFW_PRESS;
                boolean fovDown = GLFW.glfwGetKey(renderer.window(), GLFW.GLFW_KEY_PAGE_DOWN)
                        == GLFW.GLFW_PRESS;
                if (!options.visible() && ((fovUp && !previousFovUp)
                        || (fovDown && !previousFovDown))) {
                    float fov = Math.max(40, Math.min(120,
                            config.display().fov() + (fovUp ? 2 : -2)));
                    NativeConfig.DisplaySettings display = withFov(config.display(), fov);
                    config = config.withDisplay(display);
                    config.save();
                    options.updateConfig(config);
                    game.updateSettings(config);
                    log.write("FOV hotkey value=" + Math.round(fov));
                }
                previousFovUp = fovUp;
                previousFovDown = fovDown;
                InputFrame input = game.pollInput(renderer.window(), !options.visible());
                if (options.process(input)) {
                    config = options.config();
                    config.save();
                    renderer.applyDisplaySettings(config.display());
                    game.updateSettings(config);
                }
                RgbaImage surface = options.render(game.frame());
                long gameSequence = game.frameSequence();
                long revision = gameSequence * 1_000_003L + options.revision();
                long rateNow = System.nanoTime();
                if (rateNow - titleRateStart >= 500_000_000L) {
                    double currentGameRate = (gameSequence - titleGameStart)
                            * 1_000_000_000d / (rateNow - titleRateStart);
                    measuredGameRate = measuredGameRate * 0.65d + currentGameRate * 0.35d;
                    titleRateStart = rateNow;
                    titleGameStart = gameSequence;
                }
                boolean presented = renderer.draw(surface, revision,
                        options.visible() ? "NATIVE OPTIONS" : game.status(), frame,
                        game.peerPingMillis(), measuredGameRate);
                frame++;
                if (presented) rateFrames++;
                long now = System.nanoTime();
                if (now - rateStart >= 5_000_000_000L) {
                    long gameFrames = gameSequence - rateGameStart;
                    logRates(log, now - rateStart, rateFrames,
                            gameFrames);
                    if (gameFrames == 0 && gameSequence > 0 && !stallDumped) {
                        logThreadDump(log);
                        stallDumped = true;
                    } else if (gameFrames > 0) {
                        stallDumped = false;
                    }
                    rateStart = now;
                    rateFrames = 0;
                    rateGameStart = gameSequence;
                }
                if (smoke && frame >= 300 && game.hasVisibleContent()) {
                    break;
                }
                if (smoke && frame >= 3_600) {
                    throw new IllegalStateException("Recovered game produced no visible frame");
                }
                LockSupport.parkNanos(2_000_000L);
            }
            long elapsed = System.nanoTime() - rateStart;
            if (elapsed >= 500_000_000L) {
                logRates(log, elapsed, rateFrames,
                        game.frameSequence() - rateGameStart);
            }
        }
    }

    private static NativeConfig.DisplaySettings withFov(
            NativeConfig.DisplaySettings display, float fov) {
        return new NativeConfig.DisplaySettings(display.orientation(), display.windowMode(),
                display.width(), display.height(), display.renderScale(),
                display.textureFilter(), display.hudFilter(), display.msaa(),
                display.sharpenStrength(), fov, display.frameRate(),
                display.customFrameRate(), display.monitor(), display.vsync());
    }

    private static void applyLaunchOverrides(String[] arguments) {
        for (String argument : arguments) {
            if (argument.startsWith("--match=")) {
                System.setProperty("lpsh.matchMode", argument.substring("--match=".length()));
            } else if (argument.startsWith("--address=")) {
                System.setProperty("lpsh.directAddress",
                        argument.substring("--address=".length()));
            } else if (argument.startsWith("--game-mode=")) {
                System.setProperty("lpsh.directGameMode",
                        argument.substring("--game-mode=".length()).toLowerCase());
            } else if (argument.startsWith("--port=")) {
                System.setProperty("lpsh.directPort",
                        argument.substring("--port=".length()));
            }
        }
    }

    private static void logRates(DiagnosticLog log, long elapsedNanos,
                                 long presentedFrames, long gameFrames) {
        double seconds = elapsedNanos / 1_000_000_000d;
        log.write(String.format(java.util.Locale.ROOT,
                "Frame rates game=%.2f fps presentation=%.2f fps%s",
                gameFrames / seconds, presentedFrames / seconds,
                gameFrames == 0 ? " rendererStage="
                        + HardwareFrameBridge.driverStageDiagnostic() : ""));
    }

    private static void logThreadDump(DiagnosticLog log) {
        StringBuilder report = new StringBuilder("GAME FRAME STALL THREAD DUMP");
        Thread.getAllStackTraces().entrySet().stream()
                .sorted(Comparator.comparing(entry -> entry.getKey().getName()))
                .forEach(entry -> appendThread(report, entry));
        log.writeCritical(report.toString());
    }

    private static void appendThread(StringBuilder report,
                                     Map.Entry<Thread, StackTraceElement[]> entry) {
        Thread thread = entry.getKey();
        report.append(System.lineSeparator()).append('"').append(thread.getName())
                .append("\" id=").append(thread.threadId())
                .append(" state=").append(thread.getState());
        for (StackTraceElement element : entry.getValue()) {
            report.append(System.lineSeparator()).append("    at ").append(element);
        }
    }
}
