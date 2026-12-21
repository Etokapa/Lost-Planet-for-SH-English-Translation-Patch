package opendoja.g3d;

import com.jogamp.opengl.GL;
import com.jogamp.opengl.GL2;
import com.jogamp.opengl.GLAutoDrawable;
import com.jogamp.opengl.GLCapabilities;
import com.jogamp.opengl.GLContext;
import com.jogamp.opengl.GLDrawableFactory;
import com.jogamp.opengl.GLOffscreenAutoDrawable;
import com.jogamp.opengl.GLProfile;
import opendoja.host.OpenDoJaLaunchArgs;
import opendoja.host.OpenDoJaLog;

import java.awt.Rectangle;
import java.awt.image.BufferedImage;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.IntBuffer;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Map;

/**
 * Hardware raster stage for the DoJa/MascotCapsule Graphics3D path.
 * Transform, clipping and handset lighting remain deterministic on the CPU;
 * triangles, depth, texturing, fog and blending are rasterized by OpenGL.
 */
final class HardwareMascot3DRenderer {
    private static final String VERTEX_SHADER = """
            #version 120
            varying float vFogDistance;
            void main() {
                gl_Position = ftransform();
                gl_FrontColor = gl_Color;
                gl_TexCoord[0] = gl_MultiTexCoord0;
                gl_TexCoord[1] = gl_MultiTexCoord1;
                vFogDistance = gl_MultiTexCoord2.x;
            }
            """;
    private static final String FRAGMENT_SHADER = """
            #version 120
            uniform sampler2D uBaseTexture;
            uniform sampler2D uSphereTexture;
            uniform bool uTextured;
            uniform bool uSphereMapped;
            uniform vec4 uModulationColor;
            uniform bool uToon;
            uniform float uToonThreshold;
            uniform float uToonMid;
            uniform float uToonShadow;
            uniform int uFogMode;
            uniform vec3 uFogColor;
            uniform float uFogNear;
            uniform float uFogFar;
            uniform float uFogDensity;
            uniform bool uPremultiplyRgb;
            varying float vFogDistance;
            void main() {
                vec4 color = gl_Color * uModulationColor;
                if (uTextured) {
                    color *= texture2DProj(uBaseTexture, gl_TexCoord[0]);
                }
                if (uSphereMapped) {
                    vec3 sphere = texture2D(uSphereTexture, gl_TexCoord[1].xy).rgb;
                    color.rgb = (color.rgb + sphere) * 0.5;
                }
                if (uToon) {
                    float luminance = dot(color.rgb, vec3(0.30078125, 0.5859375, 0.11328125));
                    float toonScale = luminance >= uToonThreshold ? uToonMid : uToonShadow;
                    color.rgb *= toonScale;
                }
                if (uFogMode != 0) {
                    float amount = uFogMode == 2
                        ? 1.0 - exp(-max(0.0, uFogDensity) * max(0.0, vFogDistance))
                        : (vFogDistance - uFogNear) / max(0.000001, uFogFar - uFogNear);
                    color.rgb = mix(color.rgb, uFogColor, clamp(amount, 0.0, 1.0));
                }
                if (color.a <= 0.0) discard;
                if (uPremultiplyRgb) color.rgb *= color.a;
                gl_FragColor = color;
            }
            """;

    private final Map<SoftwareTexture, int[]> textureCache = new IdentityHashMap<>();
    private GLOffscreenAutoDrawable drawable;
    private int drawableWidth = -1;
    private int drawableHeight = -1;
    private int drawableSamples = -1;
    private int backgroundTexture;
    private int shaderProgram;
    private ByteBuffer upload;
    private ByteBuffer readback;
    private boolean failureLogged;
    private boolean successLogged;
    private int loggedFallbackScale = -1;

    boolean enabled() {
        return "hardware".equalsIgnoreCase(System.getProperty(OpenDoJaLaunchArgs.OPEN_GLES_RENDERER, "software"));
    }

    boolean render(BufferedImage target, List<Software3DContext.HardwareDrawBatch> batches) {
        if (!enabled() || target == null || batches.isEmpty()) {
            return false;
        }
        var driverLock = HardwareFrameBridge.graphicsDriverLock();
        HardwareFrameBridge.markDriverStage("waiting-driver-lock");
        driverLock.lock();
        try {
            return renderExclusive(target, batches);
        } finally {
            driverLock.unlock();
            HardwareFrameBridge.markDriverStage("idle");
        }
    }

    private boolean renderExclusive(BufferedImage target,
                                    List<Software3DContext.HardwareDrawBatch> batches) {
        int width = target.getWidth();
        int height = target.getHeight();
        int requestedScale = Math.max(1, Math.min(4,
                OpenDoJaLaunchArgs.openGlesSupersampleScale()));
        int targetWidth = OpenDoJaLaunchArgs.openGlesTargetWidth(width);
        int targetHeight = OpenDoJaLaunchArgs.openGlesTargetHeight(height);
        int requestedMsaa = OpenDoJaLaunchArgs.openGlesMsaa();
        int actualMsaa = requestedMsaa;
        int scale;
        do {
            scale = requestedScale;
            HardwareFrameBridge.markDriverStage("allocating-framebuffer");
            while (scale > 0 && !ensureDrawable(safeDimension(targetWidth, scale),
                    safeDimension(targetHeight, scale), actualMsaa)) {
                scale--;
            }
            if (scale > 0) {
                break;
            }
            actualMsaa = lowerSamples(actualMsaa);
        } while (actualMsaa >= 0);
        if (actualMsaa < 0) {
            scale = 0;
        }
        if (scale <= 0) {
            return false;
        }
        if (actualMsaa != requestedMsaa) {
            OpenDoJaLog.warn(HardwareMascot3DRenderer.class,
                    "OpenGL MSAA fell back from " + requestedMsaa + "x to "
                            + actualMsaa + "x");
        }
        if (scale != requestedScale && loggedFallbackScale != scale) {
            loggedFallbackScale = scale;
            OpenDoJaLog.warn(HardwareMascot3DRenderer.class,
                    "OpenGL framebuffer allocation fell back from " + requestedScale
                            + "x to " + scale + "x");
        }
        int highWidth = targetWidth * scale;
        int highHeight = targetHeight * scale;
        GLContext context = drawable.getContext();
        boolean current = false;
        try {
            HardwareFrameBridge.markDriverStage("acquiring-jogl-context");
            current = context.makeCurrent() != GLContext.CONTEXT_NOT_CURRENT;
            if (!current) {
                return false;
            }
            GL2 gl = drawable.getGL().getGL2();
            HardwareFrameBridge.markDriverStage("preparing-high-resolution-frame");
            ensureProgram(gl);
            HardwareFrameBridge.FramePixels accumulated =
                    HardwareFrameBridge.accumulatedBackground(
                            target, highWidth, highHeight);
            if (accumulated == null) {
                uploadBackground(gl, target);
            } else {
                uploadBackground(gl, accumulated);
            }
            prepareFrame(gl, width, height, highWidth, highHeight);
            drawBatches(gl, batches, width, height, highWidth, highHeight);
            gl.glDisable(GL.GL_SCISSOR_TEST);
            gl.glFlush();
            HardwareFrameBridge.markDriverStage("reading-high-resolution-frame");
            int[] highResolution = readBack(gl, highWidth, highHeight);
            HardwareFrameBridge.markDriverStage("composing-compatibility-frame");
            // The compatibility image exists only so Java2D can add the HUD and
            // menus before the high-resolution frame is presented. A second GL
            // render/readback doubled the driver work and glFinish could block
            // the recovered game thread indefinitely. glReadPixels already
            // synchronizes the pixels it returns, so derive this small surface
            // with one nearest sample per logical pixel instead.
            int[] basePixels = downsampleNearest(highResolution, highWidth, highHeight,
                    width, height);
            target.setRGB(0, 0, width, height, basePixels, 0, width);
            HardwareFrameBridge.markDriverStage("publishing-frame");
            HardwareFrameBridge.publish(target, highResolution, highWidth, highHeight,
                    basePixels.clone(), width, height);
            if (!successLogged) {
                successLogged = true;
                OpenDoJaLog.info(HardwareMascot3DRenderer.class,
                        "MascotCapsule hardware renderer active: " + drawable.getGLProfile().getName()
                                + " internalScale=" + scale + "x framebuffer="
                                + highWidth + "x" + highHeight + " msaa=" + actualMsaa);
            }
            return gl.glGetError() == GL.GL_NO_ERROR;
        } catch (RuntimeException exception) {
            if (!failureLogged) {
                failureLogged = true;
                OpenDoJaLog.warn(HardwareMascot3DRenderer.class,
                        "MascotCapsule hardware renderer failed; using deterministic software fallback", exception);
            }
            return false;
        } finally {
            if (current) {
                context.release();
            }
        }
    }

    private void drawBatches(GL2 gl,
                             List<Software3DContext.HardwareDrawBatch> batches,
                             int width, int height,
                             int framebufferWidth, int framebufferHeight) {
        DepthRange depthRange = depthRange(batches);
        for (Software3DContext.HardwareDrawBatch batch : batches) {
            applyClip(gl, batch.clip(), width, height, framebufferWidth, framebufferHeight);
            for (Software3DContext.ProjectedPolygon polygon : batch.polygons()) {
                drawPolygon(gl, polygon, width, height, depthRange);
            }
        }
    }

    private boolean ensureDrawable(int width, int height, int samples) {
        if (width <= 0 || height <= 0
                || (long) width * height > Integer.MAX_VALUE / 4L) {
            return false;
        }
        if (drawable != null && drawableWidth == width && drawableHeight == height
                && drawableSamples == samples) {
            return true;
        }
        destroy();
        try {
            GLProfile profile = GLProfile.getMaxFixedFunc(true);
            GLCapabilities capabilities = new GLCapabilities(profile);
            capabilities.setOnscreen(false);
            capabilities.setPBuffer(true);
            capabilities.setDoubleBuffered(false);
            capabilities.setAlphaBits(8);
            capabilities.setDepthBits(24);
            capabilities.setSampleBuffers(samples > 0);
            capabilities.setNumSamples(samples);
            GLDrawableFactory factory = GLDrawableFactory.getFactory(profile);
            drawable = factory.createOffscreenAutoDrawable(null, capabilities, null, width, height);
            drawable.display();
            drawableWidth = width;
            drawableHeight = height;
            drawableSamples = samples;
            GLContext context = drawable.getContext();
            if (context.makeCurrent() == GLContext.CONTEXT_NOT_CURRENT) {
                destroy();
                return false;
            }
            boolean tooLarge;
            try {
                GL2 gl = drawable.getGL().getGL2();
                int[] maximumTexture = new int[1];
                int[] maximumViewport = new int[2];
                gl.glGetIntegerv(GL.GL_MAX_TEXTURE_SIZE, maximumTexture, 0);
                gl.glGetIntegerv(GL2.GL_MAX_VIEWPORT_DIMS, maximumViewport, 0);
                tooLarge = width > maximumTexture[0] || height > maximumTexture[0]
                        || width > maximumViewport[0] || height > maximumViewport[1];
            } finally {
                if (context.isCurrent()) {
                    context.release();
                }
            }
            if (tooLarge) {
                destroy();
                return false;
            }
            return true;
        } catch (RuntimeException exception) {
            destroy();
            return false;
        }
    }

    private void destroy() {
        if (drawable != null) {
            drawable.destroy();
        }
        drawable = null;
        drawableWidth = -1;
        drawableHeight = -1;
        drawableSamples = -1;
        backgroundTexture = 0;
        shaderProgram = 0;
        textureCache.clear();
    }

    private void ensureProgram(GL2 gl) {
        if (shaderProgram != 0) {
            return;
        }
        int vertex = compile(gl, GL2.GL_VERTEX_SHADER, VERTEX_SHADER);
        int fragment = compile(gl, GL2.GL_FRAGMENT_SHADER, FRAGMENT_SHADER);
        shaderProgram = gl.glCreateProgram();
        gl.glAttachShader(shaderProgram, vertex);
        gl.glAttachShader(shaderProgram, fragment);
        gl.glLinkProgram(shaderProgram);
        int[] linked = new int[1];
        gl.glGetProgramiv(shaderProgram, GL2.GL_LINK_STATUS, linked, 0);
        gl.glDeleteShader(vertex);
        gl.glDeleteShader(fragment);
        if (linked[0] == 0) {
            throw new IllegalStateException("MascotCapsule hardware shader link failed: " + programLog(gl, shaderProgram));
        }
    }

    private static int compile(GL2 gl, int type, String source) {
        int shader = gl.glCreateShader(type);
        String[] sources = {source};
        int[] lengths = {source.length()};
        gl.glShaderSource(shader, 1, sources, lengths, 0);
        gl.glCompileShader(shader);
        int[] compiled = new int[1];
        gl.glGetShaderiv(shader, GL2.GL_COMPILE_STATUS, compiled, 0);
        if (compiled[0] == 0) {
            throw new IllegalStateException("MascotCapsule hardware shader compile failed: " + shaderLog(gl, shader));
        }
        return shader;
    }

    private void uploadBackground(GL2 gl, BufferedImage target) {
        int width = target.getWidth();
        int height = target.getHeight();
        int[] pixels = target.getRGB(0, 0, width, height, null, 0, width);
        uploadBackground(gl, pixels, width, height);
    }

    private void uploadBackground(GL2 gl, HardwareFrameBridge.FramePixels target) {
        uploadBackground(gl, target.argb(), target.width(), target.height());
    }

    private void uploadBackground(GL2 gl, int[] pixels, int width, int height) {
        if (backgroundTexture == 0) {
            int[] ids = new int[1];
            gl.glGenTextures(1, ids, 0);
            backgroundTexture = ids[0];
        }
        upload = intBuffer(pixels, upload);
        gl.glActiveTexture(GL.GL_TEXTURE0);
        gl.glBindTexture(GL.GL_TEXTURE_2D, backgroundTexture);
        textureParameters(gl, false);
        gl.glTexImage2D(GL.GL_TEXTURE_2D, 0, GL.GL_RGBA, width, height, 0,
                GL2.GL_BGRA, GL.GL_UNSIGNED_BYTE, upload);
    }

    private void prepareFrame(GL2 gl, int width, int height,
                              int framebufferWidth, int framebufferHeight) {
        gl.glViewport(0, 0, framebufferWidth, framebufferHeight);
        gl.glDisable(GL.GL_SCISSOR_TEST);
        gl.glDisable(GL.GL_DEPTH_TEST);
        gl.glDepthMask(false);
        gl.glDisable(GL.GL_BLEND);
        gl.glUseProgram(0);
        gl.glMatrixMode(GL2.GL_PROJECTION);
        gl.glLoadIdentity();
        gl.glOrtho(0, width, height, 0, -1, 1);
        gl.glMatrixMode(GL2.GL_MODELVIEW);
        gl.glLoadIdentity();
        gl.glEnable(GL.GL_TEXTURE_2D);
        gl.glBindTexture(GL.GL_TEXTURE_2D, backgroundTexture);
        gl.glColor4f(1f, 1f, 1f, 1f);
        gl.glBegin(GL2.GL_QUADS);
        gl.glTexCoord2f(0f, 0f); gl.glVertex2f(0f, 0f);
        gl.glTexCoord2f(1f, 0f); gl.glVertex2f(width, 0f);
        gl.glTexCoord2f(1f, 1f); gl.glVertex2f(width, height);
        gl.glTexCoord2f(0f, 1f); gl.glVertex2f(0f, height);
        gl.glEnd();
        gl.glDisable(GL.GL_TEXTURE_2D);
        gl.glDepthMask(true);
        gl.glClearDepth(1d);
        gl.glClear(GL.GL_DEPTH_BUFFER_BIT);
        gl.glUseProgram(shaderProgram);
        uniform1i(gl, "uBaseTexture", 0);
        uniform1i(gl, "uSphereTexture", 1);
    }

    private void drawPolygon(GL2 gl, Software3DContext.ProjectedPolygon polygon,
                             int width, int height, DepthRange range) {
        if (OpenDoJaLog.isDebugEnabled()) {
            OpenDoJaLog.debug(HardwareMascot3DRenderer.class,
                    "polygon blend=" + polygon.blendMode() + " depthTest=" + polygon.depthTest()
                            + " depthWrite=" + polygon.depthWrite() + " depth="
                            + java.util.Arrays.toString(polygon.depthValues())
                            + " textured=" + (polygon.texture() != null)
                            + " paletteZero=" + polygon.transparentPaletteZero());
        }
        if (!polygon.closed()) {
            gl.glUseProgram(0);
            gl.glDisable(GL.GL_TEXTURE_2D);
            gl.glDisable(GL.GL_DEPTH_TEST);
            setColor(gl, polygon.color());
            gl.glBegin(GL2.GL_LINE_STRIP);
            for (int i = 0; i < polygon.xs().length; i++) {
                gl.glVertex2f(polygon.xs()[i], polygon.ys()[i]);
            }
            gl.glEnd();
            gl.glUseProgram(shaderProgram);
            return;
        }
        configureDepth(gl, polygon);
        configureBlend(gl, polygon.blendMode());
        SoftwareTexture texture = polygon.texture();
        bindTexture(gl, texture, polygon.transparentPaletteZero(), 0);
        bindTexture(gl, polygon.sphereTexture(), false, 1);
        uniform1i(gl, "uTextured", texture == null ? 0 : 1);
        uniform1i(gl, "uSphereMapped", polygon.sphereTexture() == null ? 0 : 1);
        uniform1i(gl, "uToon", polygon.toonShader() == null ? 0 : 1);
        if (polygon.toonShader() != null) {
            uniform1f(gl, "uToonThreshold", polygon.toonShader().threshold() / 255f);
            uniform1f(gl, "uToonMid", polygon.toonShader().mid() / 255f);
            uniform1f(gl, "uToonShadow", polygon.toonShader().shadow() / 255f);
        }
        configureFog(gl, polygon.fog());
        int modulation = polygon.color();
        int modulationLocation = gl.glGetUniformLocation(shaderProgram, "uModulationColor");
        gl.glUniform4f(modulationLocation, ((modulation >>> 16) & 255) / 255f,
                ((modulation >>> 8) & 255) / 255f, (modulation & 255) / 255f,
                ((modulation >>> 24) & 255) / 255f);
        float[] vertexColors = polygon.vertexModulationColors();
        gl.glBegin(GL2.GL_TRIANGLE_FAN);
        for (int i = 0; i < polygon.xs().length; i++) {
            if (vertexColors != null && vertexColors.length >= (i + 1) * 4) {
                gl.glColor4f(vertexColors[i * 4 + 1] / 255f, vertexColors[i * 4 + 2] / 255f,
                        vertexColors[i * 4 + 3] / 255f, vertexColors[i * 4] / 255f);
            } else {
                gl.glColor4f(1f, 1f, 1f, 1f);
            }
            float depth = polygon.depthValues()[Math.min(i, polygon.depthValues().length - 1)];
            if (texture != null && polygon.textureCoords() != null && polygon.textureCoords().length >= (i + 1) * 2) {
                float u = polygon.textureCoords()[i * 2] / texture.logicalWidth();
                float v = polygon.textureCoords()[i * 2 + 1] / texture.logicalHeight();
                float q = polygon.perspective() ? Math.max(0.000001f, depth) : 1f;
                gl.glMultiTexCoord4f(GL.GL_TEXTURE0, u * q, v * q, 0f, q);
            }
            gl.glMultiTexCoord2f(GL.GL_TEXTURE1, polygon.xs()[i] / width, polygon.ys()[i] / height);
            float distance = polygon.perspective() ? 1f / Math.max(0.000001f, depth) : Math.abs(depth);
            gl.glMultiTexCoord1f(GL.GL_TEXTURE2, distance);
            gl.glVertex3f(polygon.xs()[i], polygon.ys()[i], normalizeDepth(depth, range));
        }
        gl.glEnd();
    }

    private void bindTexture(GL2 gl, SoftwareTexture texture, boolean transparentPaletteZero, int unit) {
        gl.glActiveTexture(GL.GL_TEXTURE0 + unit);
        if (texture == null) {
            gl.glBindTexture(GL.GL_TEXTURE_2D, 0);
            return;
        }
        int variant = transparentPaletteZero ? 1 : 0;
        int[] ids = textureCache.computeIfAbsent(texture, ignored -> new int[2]);
        if (ids[variant] == 0) {
            int[] generated = new int[1];
            gl.glGenTextures(1, generated, 0);
            ids[variant] = generated[0];
            gl.glBindTexture(GL.GL_TEXTURE_2D, ids[variant]);
            textureParameters(gl, texture.repeatEnabled());
            upload = intBuffer(texture.argbPixels(transparentPaletteZero), upload);
            gl.glTexImage2D(GL.GL_TEXTURE_2D, 0, GL.GL_RGBA, texture.width(), texture.height(), 0,
                    GL2.GL_BGRA, GL.GL_UNSIGNED_BYTE, upload);
        } else {
            gl.glBindTexture(GL.GL_TEXTURE_2D, ids[variant]);
        }
        gl.glActiveTexture(GL.GL_TEXTURE0);
    }

    private static void textureParameters(GL2 gl, boolean repeat) {
        int filter = "bilinear".equals(OpenDoJaLaunchArgs.openGlesTextureFilter())
                ? GL.GL_LINEAR : GL.GL_NEAREST;
        gl.glTexParameteri(GL.GL_TEXTURE_2D, GL2.GL_TEXTURE_BASE_LEVEL, 0);
        gl.glTexParameteri(GL.GL_TEXTURE_2D, GL2.GL_TEXTURE_MAX_LEVEL, 0);
        gl.glTexParameteri(GL.GL_TEXTURE_2D, GL.GL_TEXTURE_MIN_FILTER, filter);
        gl.glTexParameteri(GL.GL_TEXTURE_2D, GL.GL_TEXTURE_MAG_FILTER, filter);
        gl.glTexParameteri(GL.GL_TEXTURE_2D, GL.GL_TEXTURE_WRAP_S, repeat ? GL.GL_REPEAT : GL2.GL_CLAMP_TO_EDGE);
        gl.glTexParameteri(GL.GL_TEXTURE_2D, GL.GL_TEXTURE_WRAP_T, repeat ? GL.GL_REPEAT : GL2.GL_CLAMP_TO_EDGE);
    }

    private void configureDepth(GL2 gl, Software3DContext.ProjectedPolygon polygon) {
        if (polygon.depthTest()) {
            gl.glEnable(GL.GL_DEPTH_TEST);
            // glOrtho(near=-1, far=1) reverses the submitted Z axis. Smaller
            // window depth therefore corresponds to the larger DoJa depth
            // value used by the software compatibility path.
            gl.glDepthFunc(GL.GL_LEQUAL);
        } else {
            gl.glDisable(GL.GL_DEPTH_TEST);
        }
        gl.glDepthMask(polygon.depthWrite());
    }

    private void configureBlend(GL2 gl, Software3DContext.BlendOp blend) {
        gl.glBlendEquation(GL2.GL_FUNC_ADD);
        uniform1i(gl, "uPremultiplyRgb", 0);
        switch (blend) {
            case REPLACE -> gl.glDisable(GL.GL_BLEND);
            case ALPHA -> {
                gl.glEnable(GL.GL_BLEND);
                gl.glBlendFunc(GL.GL_SRC_ALPHA, GL.GL_ONE_MINUS_SRC_ALPHA);
            }
            case HALF -> {
                gl.glEnable(GL.GL_BLEND);
                uniform1i(gl, "uPremultiplyRgb", 1);
                gl.glBlendColor(0f, 0f, 0f, 0.5f);
                gl.glBlendFunc(GL2.GL_CONSTANT_ALPHA, GL2.GL_ONE_MINUS_CONSTANT_ALPHA);
            }
            case ADD -> {
                gl.glEnable(GL.GL_BLEND);
                uniform1i(gl, "uPremultiplyRgb", 1);
                gl.glBlendFunc(GL.GL_ONE, GL.GL_ONE);
            }
            case SUB -> {
                gl.glEnable(GL.GL_BLEND);
                uniform1i(gl, "uPremultiplyRgb", 1);
                gl.glBlendEquation(GL2.GL_FUNC_REVERSE_SUBTRACT);
                gl.glBlendFunc(GL.GL_ONE, GL.GL_ONE);
            }
        }
    }

    private void configureFog(GL2 gl, Software3DContext.FogState fog) {
        if (fog == null) {
            uniform1i(gl, "uFogMode", 0);
            return;
        }
        uniform1i(gl, "uFogMode", fog.mode() == 80 ? 2 : 1);
        uniform1f(gl, "uFogNear", fog.linearNear());
        uniform1f(gl, "uFogFar", fog.linearFar());
        uniform1f(gl, "uFogDensity", fog.density());
        int color = fog.color();
        int location = gl.glGetUniformLocation(shaderProgram, "uFogColor");
        gl.glUniform3f(location, ((color >>> 16) & 255) / 255f, ((color >>> 8) & 255) / 255f,
                (color & 255) / 255f);
    }

    private static void applyClip(GL2 gl, Rectangle clip, int width, int height,
                                  int framebufferWidth, int framebufferHeight) {
        if (clip == null) {
            gl.glDisable(GL.GL_SCISSOR_TEST);
            return;
        }
        Rectangle bounds = clip.intersection(new Rectangle(0, 0, width, height));
        if (bounds.isEmpty()) {
            gl.glEnable(GL.GL_SCISSOR_TEST);
            gl.glScissor(0, 0, 0, 0);
            return;
        }
        gl.glEnable(GL.GL_SCISSOR_TEST);
        int left = (int) Math.floor((double) bounds.x * framebufferWidth / width);
        int right = (int) Math.ceil((double) (bounds.x + bounds.width)
                * framebufferWidth / width);
        int bottom = (int) Math.floor((double) (height - bounds.y - bounds.height)
                * framebufferHeight / height);
        int top = (int) Math.ceil((double) (height - bounds.y) * framebufferHeight / height);
        gl.glScissor(left, bottom, Math.max(0, right - left), Math.max(0, top - bottom));
    }

    private int[] readBack(GL2 gl, int width, int height) {
        int bytes = width * height * 4;
        if (readback == null || readback.capacity() < bytes) {
            readback = ByteBuffer.allocateDirect(bytes).order(ByteOrder.nativeOrder());
        }
        readback.clear();
        gl.glReadPixels(0, 0, width, height, GL2.GL_BGRA, GL.GL_UNSIGNED_BYTE, readback);
        IntBuffer source = readback.asIntBuffer();
        int[] pixels = new int[width * height];
        for (int y = 0; y < height; y++) {
            source.position((height - 1 - y) * width);
            source.get(pixels, y * width, width);
        }
        return pixels;
    }

    private static int[] downsampleNearest(int[] source, int sourceWidth, int sourceHeight,
                                           int targetWidth, int targetHeight) {
        int[] target = new int[targetWidth * targetHeight];
        for (int y = 0; y < targetHeight; y++) {
            int sourceY = Math.min(sourceHeight - 1,
                    (int) ((long) y * sourceHeight / targetHeight));
            int sourceRow = sourceY * sourceWidth;
            int targetRow = y * targetWidth;
            for (int x = 0; x < targetWidth; x++) {
                int sourceX = Math.min(sourceWidth - 1,
                        (int) ((long) x * sourceWidth / targetWidth));
                target[targetRow + x] = source[sourceRow + sourceX];
            }
        }
        return target;
    }

    private static int safeDimension(int base, int scale) {
        long value = (long) base * scale;
        return value > Integer.MAX_VALUE ? -1 : (int) value;
    }

    private static int lowerSamples(int samples) {
        return switch (samples) {
            case 8 -> 4;
            case 4 -> 2;
            case 2 -> 0;
            default -> -1;
        };
    }

    private static DepthRange depthRange(List<Software3DContext.HardwareDrawBatch> batches) {
        float min = Float.POSITIVE_INFINITY;
        float max = Float.NEGATIVE_INFINITY;
        for (Software3DContext.HardwareDrawBatch batch : batches) {
            for (Software3DContext.ProjectedPolygon polygon : batch.polygons()) {
                for (float depth : polygon.depthValues()) {
                    if (Float.isFinite(depth)) {
                        min = Math.min(min, depth);
                        max = Math.max(max, depth);
                    }
                }
            }
        }
        if (!Float.isFinite(min) || !Float.isFinite(max) || max - min < 0.000001f) {
            return new DepthRange(0f, 1f);
        }
        return new DepthRange(min, max);
    }

    private static float normalizeDepth(float depth, DepthRange range) {
        float normalized = (depth - range.min()) / Math.max(0.000001f, range.max() - range.min());
        // Keep the farthest value just inside the representable depth range;
        // exact 1.0 can lose an equality comparison on some Windows drivers.
        return (Math.max(0f, Math.min(1f, normalized)) * 2f - 1f) * 0.9998f;
    }

    private static ByteBuffer intBuffer(int[] pixels, ByteBuffer current) {
        int bytes = pixels.length * 4;
        ByteBuffer result = current;
        if (result == null || result.capacity() < bytes) {
            result = ByteBuffer.allocateDirect(bytes).order(ByteOrder.nativeOrder());
        }
        result.clear();
        result.asIntBuffer().put(pixels);
        result.limit(bytes);
        return result;
    }

    private static void setColor(GL2 gl, int argb) {
        gl.glColor4f(((argb >>> 16) & 255) / 255f, ((argb >>> 8) & 255) / 255f,
                (argb & 255) / 255f, ((argb >>> 24) & 255) / 255f);
    }

    private void uniform1i(GL2 gl, String name, int value) {
        gl.glUniform1i(gl.glGetUniformLocation(shaderProgram, name), value);
    }

    private void uniform1f(GL2 gl, String name, float value) {
        gl.glUniform1f(gl.glGetUniformLocation(shaderProgram, name), value);
    }

    private static String shaderLog(GL2 gl, int shader) {
        int[] length = new int[1];
        gl.glGetShaderiv(shader, GL2.GL_INFO_LOG_LENGTH, length, 0);
        byte[] bytes = new byte[Math.max(1, length[0])];
        gl.glGetShaderInfoLog(shader, bytes.length, null, 0, bytes, 0);
        return new String(bytes).trim();
    }

    private static String programLog(GL2 gl, int program) {
        int[] length = new int[1];
        gl.glGetProgramiv(program, GL2.GL_INFO_LOG_LENGTH, length, 0);
        byte[] bytes = new byte[Math.max(1, length[0])];
        gl.glGetProgramInfoLog(program, bytes.length, null, 0, bytes, 0);
        return new String(bytes).trim();
    }

    private record DepthRange(float min, float max) {
    }
}
