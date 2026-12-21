package lpsh.nativeclient.platform;

import lpsh.nativeclient.assets.RgbaImage;
import opendoja.g3d.HardwareFrameBridge;
import org.lwjgl.glfw.GLFWErrorCallback;
import org.lwjgl.opengl.GL;
import org.lwjgl.opengl.GLCapabilities;
import org.lwjgl.system.MemoryStack;

import java.nio.IntBuffer;
import java.util.Locale;

import static org.lwjgl.glfw.GLFW.*;
import static org.lwjgl.opengl.GL33C.*;
import static org.lwjgl.system.MemoryUtil.NULL;

/**
 * Native OpenGL presenter. The recovered renderer supplies a high-resolution
 * game surface; this class performs aspect-correct presentation and the final
 * output-domain reconstruction/sharpen pass.
 */
public final class OpenGLRenderer implements AutoCloseable {
    private static final String VERTEX_SHADER = """
            #version 330 core
            layout(location=0) in vec2 aPosition;
            layout(location=1) in vec2 aTexCoord;
            out vec2 vTexCoord;
            void main() {
                vTexCoord = aTexCoord;
                gl_Position = vec4(aPosition, 0.0, 1.0);
            }
            """;
    private static final String FRAGMENT_SHADER = """
            #version 330 core
            uniform sampler2D uTexture;
            uniform vec2 uSourceSize;
            uniform vec2 uOutputSize;
            uniform float uSharpen;
            in vec2 vTexCoord;
            out vec4 fragColor;

            float sinc(float x) {
                x *= 3.14159265358979323846;
                return abs(x) < 0.0001 ? 1.0 : sin(x) / x;
            }
            float lanczos(float x) {
                x = abs(x);
                return x >= 2.0 ? 0.0 : sinc(x) * sinc(x * 0.5);
            }
            vec4 reconstruct(vec2 uv) {
                vec2 p = uv * uSourceSize - 0.5;
                vec2 base = floor(p);
                vec2 f = p - base;
                vec4 sum = vec4(0.0);
                float weightSum = 0.0;
                for (int y = -1; y <= 2; y++) {
                    float wy = lanczos(float(y) - f.y);
                    for (int x = -1; x <= 2; x++) {
                        float w = lanczos(float(x) - f.x) * wy;
                        vec2 sampleUv = (base + vec2(x, y) + 0.5) / uSourceSize;
                        sum += texture(uTexture, clamp(sampleUv,
                            vec2(0.5) / uSourceSize, vec2(1.0) - vec2(0.5) / uSourceSize)) * w;
                        weightSum += w;
                    }
                }
                return sum / max(weightSum, 0.0001);
            }
            void main() {
                vec2 texel = 1.0 / uOutputSize;
                vec4 center = reconstruct(vTexCoord);
                vec3 east = reconstruct(vTexCoord + vec2(texel.x, 0.0)).rgb;
                vec3 west = reconstruct(vTexCoord - vec2(texel.x, 0.0)).rgb;
                vec3 north = reconstruct(vTexCoord + vec2(0.0, texel.y)).rgb;
                vec3 south = reconstruct(vTexCoord - vec2(0.0, texel.y)).rgb;
                vec3 surround = (east + west + north + south) * 0.25;
                vec3 minimum = min(center.rgb, min(min(east, west), min(north, south)));
                vec3 maximum = max(center.rgb, max(max(east, west), max(north, south)));
                float contrast = max(maximum.r - minimum.r,
                    max(maximum.g - minimum.g, maximum.b - minimum.b));
                float adaptive = 1.0 - smoothstep(0.15, 0.85, contrast);
                vec3 sharpened = clamp(center.rgb + (center.rgb - surround)
                    * uSharpen * (0.35 + adaptive * 0.65), 0.0, 1.0);
                fragColor = vec4(sharpened, center.a);
            }
            """;

    private final DiagnosticLog log;
    private long window;
    private int program;
    private int vao;
    private int vbo;
    private int texture;
    private int textureWidth;
    private int textureHeight;
    private IntBuffer uploadBuffer;
    private long uploadedRevision = Long.MIN_VALUE;
    private NativeConfig.DisplaySettings display;
    private boolean fullscreen;
    private int windowedX;
    private int windowedY;
    private int windowedWidth;
    private int windowedHeight;
    private long rateStart = System.nanoTime();
    private long titleUpdate = rateStart;
    private long presentedSinceRate;
    private double smoothedFps;
    private GLCapabilities capabilities;

    public OpenGLRenderer(DiagnosticLog log, NativeConfig.DisplaySettings display,
                          NativeConfig.AdvancedSettings advanced) throws OpenGLStartupException {
        this.log = log;
        this.display = display;
        initialize();
    }

    public long window() {
        return window;
    }

    public boolean shouldClose() {
        return glfwWindowShouldClose(window);
    }

    public void pollEvents() {
        glfwPollEvents();
    }

    public int refreshRate() {
        var mode = glfwGetVideoMode(monitor(display.monitor()));
        return mode == null ? 60 : Math.max(1, mode.refreshRate());
    }

    public void toggleFullscreen() {
        if (!fullscreen) {
            rememberWindowedBounds();
            long monitor = monitor(display.monitor());
            try (MemoryStack stack = MemoryStack.stackPush()) {
                var mode = glfwGetVideoMode(monitor);
                if (mode != null) {
                    glfwSetWindowMonitor(window, monitor, 0, 0,
                            mode.width(), mode.height(), mode.refreshRate());
                    fullscreen = true;
                }
            }
        } else {
            glfwSetWindowMonitor(window, NULL, windowedX, windowedY,
                    Math.max(320, windowedWidth), Math.max(180, windowedHeight), GLFW_DONT_CARE);
            fullscreen = false;
        }
    }

    public Viewport viewport() {
        try (MemoryStack stack = MemoryStack.stackPush()) {
            IntBuffer width = stack.ints(0);
            IntBuffer height = stack.ints(0);
            glfwGetFramebufferSize(window, width, height);
            int logicalWidth = "portrait".equals(display.orientation())
                    ? Math.min(display.width(), display.height())
                    : Math.max(display.width(), display.height());
            int logicalHeight = "portrait".equals(display.orientation())
                    ? Math.max(display.width(), display.height())
                    : Math.min(display.width(), display.height());
            return Viewport.fit(width.get(0), height.get(0), logicalWidth, logicalHeight);
        }
    }

    public void applyDisplaySettings(NativeConfig.DisplaySettings value) {
        boolean modeChanged = !display.windowMode().equals(value.windowMode())
                || display.width() != value.width() || display.height() != value.height()
                || display.monitor() != value.monitor();
        boolean restartSetting = display.msaa() != value.msaa();
        display = value;
        glfwSwapInterval(value.vsync() ? 1 : 0);
        if (modeChanged) {
            applyWindowMode(value);
        }
        if (restartSetting) {
            log.write("MSAA change will apply when the native game is restarted");
        }
    }

    public boolean draw(RgbaImage gameSurface, long revision, String state, long frame,
                        double peerPingMillis, double gameRate) {
        if (gameSurface == null) {
            return false;
        }
        if (revision == uploadedRevision) {
            return false;
        }
        var driverLock = HardwareFrameBridge.graphicsDriverLock();
        driverLock.lock();
        try {
            uploadIfNeeded(gameSurface, revision);
            try (MemoryStack stack = MemoryStack.stackPush()) {
                IntBuffer fbWidth = stack.ints(0);
                IntBuffer fbHeight = stack.ints(0);
                glfwGetFramebufferSize(window, fbWidth, fbHeight);
                glViewport(0, 0, fbWidth.get(0), fbHeight.get(0));
            }
            glClearColor(0f, 0f, 0f, 1f);
            glClear(GL_COLOR_BUFFER_BIT);
            Viewport fitted = viewport();
            glViewport(fitted.x(), fitted.y(), fitted.width(), fitted.height());
            glUseProgram(program);
            glUniform2f(glGetUniformLocation(program, "uSourceSize"), textureWidth, textureHeight);
            glUniform2f(glGetUniformLocation(program, "uOutputSize"),
                    Math.max(1, fitted.width()), Math.max(1, fitted.height()));
            glUniform1f(glGetUniformLocation(program, "uSharpen"),
                    display.sharpenStrength() / 100f);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texture);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glBindVertexArray(0);
            glfwSwapBuffers(window);
        } finally {
            driverLock.unlock();
        }
        updateTitle(state, peerPingMillis, gameRate);
        return true;
    }

    private void initialize() throws OpenGLStartupException {
        GLFWErrorCallback.create((error, description) ->
                log.write("GLFW error " + error + ": " + GLFWErrorCallback.getDescription(description))).set();
        if (!glfwInit()) {
            throw new OpenGLStartupException("GLFW could not initialize.");
        }
        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_SAMPLES, display.msaa());
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        window = glfwCreateWindow(Math.max(320, display.width()), Math.max(180, display.height()),
                "Lost Planet SH", NULL, NULL);
        if (window == NULL) {
            throw new OpenGLStartupException("OpenGL 3.3 window creation failed. Update the GPU driver.");
        }
        glfwMakeContextCurrent(window);
        capabilities = GL.createCapabilities();
        glfwSwapInterval(display.vsync() ? 1 : 0);
        log.write("OpenGL renderer=" + glGetString(GL_RENDERER)
                + " version=" + glGetString(GL_VERSION)
                + " maxTexture=" + glGetInteger(GL_MAX_TEXTURE_SIZE)
                + " maxSamples=" + glGetInteger(GL_MAX_SAMPLES));
        log.write("OpenGL cross-context driver serialization=enabled");
        program = createProgram();
        createQuad();
        texture = glGenTextures();
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        applyWindowMode(display);
        glfwShowWindow(window);
    }

    private int createProgram() throws OpenGLStartupException {
        int vertex = compile(GL_VERTEX_SHADER, VERTEX_SHADER);
        int fragment = compile(GL_FRAGMENT_SHADER, FRAGMENT_SHADER);
        int result = glCreateProgram();
        glAttachShader(result, vertex);
        glAttachShader(result, fragment);
        glLinkProgram(result);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        if (glGetProgrami(result, GL_LINK_STATUS) == GL_FALSE) {
            throw new OpenGLStartupException("OpenGL shader link failed: " + glGetProgramInfoLog(result));
        }
        glUseProgram(result);
        glUniform1i(glGetUniformLocation(result, "uTexture"), 0);
        return result;
    }

    private static int compile(int type, String source) throws OpenGLStartupException {
        int shader = glCreateShader(type);
        glShaderSource(shader, source);
        glCompileShader(shader);
        if (glGetShaderi(shader, GL_COMPILE_STATUS) == GL_FALSE) {
            throw new OpenGLStartupException("OpenGL shader compilation failed: "
                    + glGetShaderInfoLog(shader));
        }
        return shader;
    }

    private void createQuad() {
        float[] vertices = {
                -1f, -1f, 0f, 1f,
                 1f, -1f, 1f, 1f,
                -1f,  1f, 0f, 0f,
                 1f,  1f, 1f, 0f
        };
        vao = glGenVertexArrays();
        vbo = glGenBuffers();
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, false, 4 * Float.BYTES, 0L);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, false, 4 * Float.BYTES, 2L * Float.BYTES);
        glBindVertexArray(0);
    }

    private void uploadIfNeeded(RgbaImage image, long revision) {
        if (revision == uploadedRevision) {
            return;
        }
        int[] pixels = image.pixels();
        if (uploadBuffer == null || uploadBuffer.capacity() < pixels.length) {
            if (uploadBuffer != null) {
                org.lwjgl.system.MemoryUtil.memFree(uploadBuffer);
            }
            uploadBuffer = org.lwjgl.system.MemoryUtil.memAllocInt(pixels.length);
            log.write("OpenGL persistent upload buffer="
                    + Math.round(pixels.length * Integer.BYTES / 1_048_576d) + " MiB");
        }
        uploadBuffer.clear();
        uploadBuffer.put(pixels).flip();
        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        if (textureWidth != image.width() || textureHeight != image.height()) {
            textureWidth = image.width();
            textureHeight = image.height();
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, textureWidth, textureHeight,
                    0, GL_BGRA, GL_UNSIGNED_BYTE, uploadBuffer);
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, textureWidth, textureHeight,
                    GL_BGRA, GL_UNSIGNED_BYTE, uploadBuffer);
        }
        uploadedRevision = revision;
    }

    private void updateTitle(String state, double pingMillis, double gameRate) {
        long now = System.nanoTime();
        presentedSinceRate++;
        if (now - rateStart >= 1_000_000_000L) {
            double current = presentedSinceRate * 1_000_000_000d / (now - rateStart);
            smoothedFps = smoothedFps == 0 ? current : smoothedFps * 0.65 + current * 0.35;
            rateStart = now;
            presentedSinceRate = 0;
        }
        if (now - titleUpdate < 500_000_000L) {
            return;
        }
        titleUpdate = now;
        String ping = Double.isFinite(pingMillis) && pingMillis >= 0
                ? Math.round(pingMillis) + " ms" : "Offline";
        glfwSetWindowTitle(window, String.format(Locale.ROOT,
                "Lost Planet SH \u2014 %s \u2014 %.0f Hz game / %.0f FPS display \u2014 %s",
                state, Math.max(0, gameRate), smoothedFps, ping));
    }

    private void applyWindowMode(NativeConfig.DisplaySettings value) {
        long selected = monitor(value.monitor());
        var mode = glfwGetVideoMode(selected);
        if ("windowed".equals(value.windowMode())) {
            if (fullscreen) {
                fullscreen = false;
            }
            glfwSetWindowMonitor(window, NULL, windowedX, windowedY,
                    Math.max(320, value.width()), Math.max(180, value.height()), GLFW_DONT_CARE);
            positionOnMonitor(value.monitor());
        } else if (mode != null) {
            rememberWindowedBounds();
            glfwSetWindowMonitor(window, selected, 0, 0,
                    mode.width(), mode.height(), mode.refreshRate());
            fullscreen = true;
        }
    }

    private void rememberWindowedBounds() {
        try (MemoryStack stack = MemoryStack.stackPush()) {
            IntBuffer x = stack.ints(0);
            IntBuffer y = stack.ints(0);
            IntBuffer width = stack.ints(0);
            IntBuffer height = stack.ints(0);
            glfwGetWindowPos(window, x, y);
            glfwGetWindowSize(window, width, height);
            windowedX = x.get(0);
            windowedY = y.get(0);
            windowedWidth = width.get(0);
            windowedHeight = height.get(0);
        }
    }

    private long monitor(int index) {
        var monitors = glfwGetMonitors();
        if (monitors == null || monitors.remaining() == 0) {
            return glfwGetPrimaryMonitor();
        }
        return monitors.get(Math.max(0, Math.min(index, monitors.remaining() - 1)));
    }

    private void positionOnMonitor(int index) {
        long selected = monitor(index);
        var mode = glfwGetVideoMode(selected);
        if (mode == null) {
            return;
        }
        try (MemoryStack stack = MemoryStack.stackPush()) {
            IntBuffer x = stack.ints(0);
            IntBuffer y = stack.ints(0);
            glfwGetMonitorPos(selected, x, y);
            glfwSetWindowPos(window, x.get(0) + Math.max(0, (mode.width() - display.width()) / 2),
                    y.get(0) + Math.max(0, (mode.height() - display.height()) / 2));
        }
    }

    @Override
    public void close() {
        if (uploadBuffer != null) {
            org.lwjgl.system.MemoryUtil.memFree(uploadBuffer);
            uploadBuffer = null;
        }
        if (capabilities != null) {
            glDeleteTextures(texture);
            glDeleteBuffers(vbo);
            glDeleteVertexArrays(vao);
            glDeleteProgram(program);
        }
        if (window != NULL) {
            glfwDestroyWindow(window);
            window = NULL;
        }
        glfwTerminate();
        GLFWErrorCallback callback = glfwSetErrorCallback(null);
        if (callback != null) {
            callback.free();
        }
    }
}
