package lpsh.nativeclient.legacy;

import lpsh.nativeclient.platform.DiagnosticLog;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;
import org.objectweb.asm.ClassWriter;
import org.objectweb.asm.MethodVisitor;
import org.objectweb.asm.Opcodes;

import javax.imageio.ImageIO;
import java.awt.Color;
import java.awt.image.BufferedImage;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.util.jar.JarEntry;
import java.util.jar.JarFile;
import java.util.jar.JarInputStream;
import java.util.jar.JarOutputStream;

import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertEquals;

class NativeGamePatcherTest {
    @TempDir
    Path temporary;

    @Test
    void insertsNativeFovHookBeforeLegacyPerspectiveCall() throws Exception {
        Path jarPath = temporary.resolve("game.jar");
        try (JarOutputStream jar = new JarOutputStream(java.nio.file.Files.newOutputStream(jarPath))) {
            jar.putNextEntry(new JarEntry("CameraTest.class"));
            jar.write(cameraClass());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("GameMain.class"));
            jar.write(gameMainClass());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("SceneMG.class"));
            jar.write(sceneManagerClass());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("Mgr3d.class"));
            jar.write(hudManagerClass());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("Helpetc.class"));
            jar.write(onlineMenuClass());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("P2PMgr.class"));
            jar.write(p2pManagerClass());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("lp_p2pmenu.txt"));
            jar.write(onlineDescriptions());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("RC_FILES.jar"));
            jar.write(rcFiles());
            jar.closeEntry();
            jar.putNextEntry(new JarEntry("conpane.jar"));
            jar.write(conpaneFiles());
            jar.closeEntry();
        }

        NativeGamePatcher.apply(jarPath, new DiagnosticLog(false));

        try (JarFile jar = new JarFile(jarPath.toFile())) {
            byte[] patched = jar.getInputStream(jar.getJarEntry("CameraTest.class")).readAllBytes();
            assertTrue(new String(patched, StandardCharsets.ISO_8859_1)
                    .contains("lpsh/nativeclient/settings/RuntimeTuning"));
            byte[] gameMain = jar.getInputStream(jar.getJarEntry("GameMain.class")).readAllBytes();
            String patchedGameMain = new String(gameMain, StandardCharsets.ISO_8859_1);
            assertTrue(patchedGameMain
                    .contains("lpsh/nativeclient/core/coop/CoopGameBridge"));
            assertTrue(patchedGameMain.contains("beginEnemyClearCheck"));
            assertTrue(patchedGameMain.contains("endEnemyClearCheck"));
            assertTrue(patchedGameMain.contains("MatchHistoryRecorder"));
            assertTrue(patchedGameMain.contains("recordCoopSuccess"));
            assertTrue(patchedGameMain.contains("recordCoopFailure"));
            assertEquals(1, methodCalls(gameMain, "DriveEnemyForCollisionCommon",
                    "lpsh/nativeclient/core/coop/CoopGameBridge", "beforeEnemyDamage"));
            assertEquals(1, methodCalls(gameMain, "GameProc",
                    "lpsh/nativeclient/core/coop/CoopGameBridge",
                    "applyReviveAnimation"));
            byte[] hudManager = jar.getInputStream(jar.getJarEntry("Mgr3d.class")).readAllBytes();
            assertEquals(0, methodCalls(hudManager, "DrawCyMess", "AppGB", "SET"));
            assertEquals(1, methodCalls(hudManager, "DrawCyMess",
                    "com/nttdocomo/ui/Graphics", "drawImage"));
            assertEquals(0, fieldWrites(hudManager, "DrawCyMess",
                    "Mgr3d", "isCyMessageScene"));
            assertEquals(1, methodCalls(hudManager, "DrawCyMess",
                    "lpsh/nativeclient/legacy/NativeHudFix",
                    "suppressCompetitiveMessage"));
            assertEquals(1, methodCalls(hudManager, "InitCyMessage",
                    "lpsh/nativeclient/legacy/NativeHudFix",
                    "suppressCompetitiveMessage"));
            byte[] sceneManager = jar.getInputStream(
                    jar.getJarEntry("SceneMG.class")).readAllBytes();
            String patchedSceneManager = new String(sceneManager, StandardCharsets.ISO_8859_1);
            assertTrue(patchedSceneManager
                    .contains("lpsh/nativeclient/core/coop/NativeCoopMenu"));
            assertTrue(patchedSceneManager.contains("SetWebTo"));
            byte[] onlineMenu = jar.getInputStream(
                    jar.getJarEntry("Helpetc.class")).readAllBytes();
            String patchedOnlineMenu = new String(onlineMenu, StandardCharsets.ISO_8859_1);
            assertTrue(patchedOnlineMenu.contains("openOnline"));
            assertTrue(patchedOnlineMenu.contains("CO-OP CAMPAIGN"));
            assertTrue(patchedOnlineMenu.contains("NativeMatchHistoryMenu"));
            assertTrue(patchedOnlineMenu.contains("driveIfOpen"));
            assertTrue(patchedOnlineMenu.contains("drawIfOpen"));
            assertTrue(patchedOnlineMenu.contains("recordVersus"));
            assertTrue(patchedOnlineMenu.contains("NativeVersusMatch"));
            assertEquals(0, methodCalls(onlineMenu, "DrawOnFree",
                    "com/nttdocomo/ui/Graphics", "drawString"));
            byte[] p2pManager = jar.getInputStream(
                    jar.getJarEntry("P2PMgr.class")).readAllBytes();
            assertTrue((fieldAccess(p2pManager, "NowStatus") & Opcodes.ACC_VOLATILE) != 0);
            assertTrue((fieldAccess(p2pManager, "isRun") & Opcodes.ACC_VOLATILE) != 0);
            String descriptions = new String(jar.getInputStream(
                    jar.getJarEntry("lp_p2pmenu.txt")).readAllBytes(),
                    java.nio.charset.Charset.forName("windows-31j"));
            assertTrue(descriptions.contains("Play the campaign\r\n"
                    + "together over direct IP."));
            byte[] resources = jar.getInputStream(
                    jar.getJarEntry("RC_FILES.jar")).readAllBytes();
            assertTrue(new String(nestedEntry(resources, "m5.rc"),
                    java.nio.charset.Charset.forName("windows-31j"))
                    .contains("legacy Website dialog"));
            byte[] conpane = jar.getInputStream(
                    jar.getJarEntry("conpane.jar")).readAllBytes();
            BufferedImage menu = ImageIO.read(new ByteArrayInputStream(
                    nestedEntry(conpane, "lp_02.gif")));
            assertFalse(hasOpaquePixel(menu, 0, 60, 120, 15));
        }
    }

    private static byte[] cameraClass() {
        ClassWriter writer = new ClassWriter(0);
        writer.visit(Opcodes.V17, Opcodes.ACC_PUBLIC, "CameraTest", null, "java/lang/Object", null);
        MethodVisitor method = writer.visitMethod(Opcodes.ACC_PUBLIC, "draw",
                "(Lcom/nttdocomo/ui/Graphics;)V", null, null);
        method.visitCode();
        method.visitVarInsn(Opcodes.ALOAD, 1);
        method.visitLdcInsn(16.0f);
        method.visitLdcInsn(8000.0f);
        method.visitLdcInsn(56.0f);
        method.visitMethodInsn(Opcodes.INVOKEINTERFACE, "com/nttdocomo/ui/graphics3d/Graphics3D",
                "setPerspectiveView", "(FFF)V", true);
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(4, 2);
        method.visitEnd();
        writer.visitEnd();
        return writer.toByteArray();
    }

    private static byte[] gameMainClass() {
        ClassWriter writer = new ClassWriter(0);
        writer.visit(Opcodes.V17, Opcodes.ACC_PUBLIC, "GameMain", null, "java/lang/Object", null);
        MethodVisitor method = writer.visitMethod(Opcodes.ACC_PUBLIC, "GameProc",
                "(Z)V", null, null);
        method.visitCode();
        method.visitVarInsn(Opcodes.ALOAD, 0);
        method.visitVarInsn(Opcodes.ILOAD, 1);
        method.visitMethodInsn(Opcodes.INVOKESPECIAL, "GameMain", "Draw", "(Z)V", false);
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(2, 2);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PRIVATE, "Draw",
                "(Z)V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 2);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PRIVATE, "OllEnemyDeadCheck",
                "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PRIVATE, "DriveEnemyForCollisionCommon",
                "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC, "GameToMain",
                "(IIIII)V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 6);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PRIVATE, "DrawOnMissionComplete",
                "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PRIVATE, "DrawOnMissionFailed",
                "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 1);
        method.visitEnd();
        writer.visitEnd();
        return writer.toByteArray();
    }

    private static byte[] hudManagerClass() {
        ClassWriter writer = new ClassWriter(0);
        writer.visit(Opcodes.V17, Opcodes.ACC_PUBLIC, "Mgr3d", null,
                "java/lang/Object", null);
        writer.visitField(Opcodes.ACC_PRIVATE, "gc", "Lcom/nttdocomo/ui/Graphics;",
                null, null).visitEnd();
        writer.visitField(Opcodes.ACC_PRIVATE, "isCyMessageScene", "I",
                null, null).visitEnd();
        MethodVisitor method = writer.visitMethod(Opcodes.ACC_PRIVATE, "DrawCyMess",
                "()V", null, null);
        method.visitCode();
        method.visitMethodInsn(Opcodes.INVOKESTATIC, "AppGB", "SET", "()V", false);
        method.visitVarInsn(Opcodes.ALOAD, 0);
        method.visitInsn(Opcodes.ICONST_2);
        method.visitFieldInsn(Opcodes.PUTFIELD, "Mgr3d", "isCyMessageScene", "I");
        drawCyWindow(method, true);
        drawCyWindow(method, false);
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(8, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC, "InitCyMessage",
                "(I[Ljava/lang/String;IIIII)V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 8);
        method.visitEnd();
        writer.visitEnd();
        return writer.toByteArray();
    }

    private static void drawCyWindow(MethodVisitor method, boolean debugCoordinates) {
        method.visitVarInsn(Opcodes.ALOAD, 0);
        method.visitFieldInsn(Opcodes.GETFIELD, "Mgr3d", "gc",
                "Lcom/nttdocomo/ui/Graphics;");
        method.visitInsn(Opcodes.ACONST_NULL);
        if (debugCoordinates) {
            method.visitFieldInsn(Opcodes.GETSTATIC, "AppGB", "iF", "I");
            method.visitFieldInsn(Opcodes.GETSTATIC, "AppGB", "iW", "I");
        } else {
            method.visitIntInsn(Opcodes.BIPUSH, 10);
            method.visitIntInsn(Opcodes.SIPUSH, 314);
        }
        method.visitInsn(Opcodes.ICONST_0);
        method.visitInsn(Opcodes.ICONST_0);
        method.visitIntInsn(Opcodes.SIPUSH, 219);
        method.visitIntInsn(Opcodes.BIPUSH, 48);
        method.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "com/nttdocomo/ui/Graphics",
                "drawImage", "(Lcom/nttdocomo/ui/Image;IIIIII)V", false);
    }

    private static byte[] sceneManagerClass() {
        ClassWriter writer = new ClassWriter(0);
        writer.visit(Opcodes.V17, Opcodes.ACC_PUBLIC, "SceneMG", null,
                "java/lang/Object", null);
        MethodVisitor method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "selectModeDraw", "(Z)V", null, null);
        method.visitCode();
        method.visitMethodInsn(Opcodes.INVOKESTATIC, "AppGB",
                "SetWebTo", "()V", false);
        method.visitVarInsn(Opcodes.ALOAD, 0);
        method.visitIntInsn(Opcodes.SIPUSH, 256);
        method.visitIntInsn(Opcodes.SIPUSH, 256);
        method.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "SceneMG",
                "SwitchMainScene", "(II)V", false);
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(3, 2);
        method.visitEnd();
        writer.visitEnd();
        return writer.toByteArray();
    }

    private static byte[] onlineMenuClass() {
        ClassWriter writer = new ClassWriter(0);
        writer.visit(Opcodes.V1_6, Opcodes.ACC_PUBLIC, "Helpetc", null,
                "java/lang/Object", null);
        MethodVisitor method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "DriveAppCall", "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "DrawMenue", "()V", null, null);
        method.visitCode();
        method.visitLdcInsn("FRIEND CALL");
        method.visitInsn(Opcodes.POP);
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(1, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "DriveOnOnLineMode", "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "DrawOnOnLineMode", "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "SetReslutPoint", "(III)V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 4);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "DrawOnFree", "()V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.ACONST_NULL);
        method.visitTypeInsn(Opcodes.NEW, "java/lang/StringBuffer");
        method.visitInsn(Opcodes.DUP);
        method.visitMethodInsn(Opcodes.INVOKESPECIAL, "java/lang/StringBuffer",
                "<init>", "()V", false);
        method.visitLdcInsn("P2PHOST_");
        method.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "java/lang/StringBuffer",
                "append", "(Ljava/lang/String;)Ljava/lang/StringBuffer;", false);
        method.visitInsn(Opcodes.ICONST_1);
        method.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "java/lang/StringBuffer",
                "append", "(I)Ljava/lang/StringBuffer;", false);
        method.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "java/lang/StringBuffer",
                "toString", "()Ljava/lang/String;", false);
        method.visitIntInsn(Opcodes.BIPUSH, 50);
        method.visitIntInsn(Opcodes.SIPUSH, 140);
        method.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "com/nttdocomo/ui/Graphics",
                "drawString", "(Ljava/lang/String;II)V", false);
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(5, 1);
        method.visitEnd();
        method = writer.visitMethod(Opcodes.ACC_PUBLIC,
                "DriveOnFree", "(Z)V", null, null);
        method.visitCode();
        method.visitInsn(Opcodes.RETURN);
        method.visitMaxs(0, 2);
        method.visitEnd();
        writer.visitEnd();
        return writer.toByteArray();
    }

    private static byte[] onlineDescriptions() {
        String[] lines = new String[31];
        java.util.Arrays.fill(lines, " ");
        lines[30] = "";
        return String.join("\r\n", lines).getBytes(
                java.nio.charset.Charset.forName("windows-31j"));
    }

    private static byte[] p2pManagerClass() {
        ClassWriter writer = new ClassWriter(0);
        writer.visit(Opcodes.V1_6, Opcodes.ACC_PUBLIC, "P2PMgr", null,
                "java/lang/Object", null);
        writer.visitField(Opcodes.ACC_PUBLIC, "NowStatus", "I", null, 0).visitEnd();
        writer.visitField(Opcodes.ACC_PUBLIC, "isRun", "Z", null, true).visitEnd();
        writer.visitEnd();
        return writer.toByteArray();
    }

    private static byte[] rcFiles() throws Exception {
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        try (JarOutputStream jar = new JarOutputStream(output)) {
            jar.putNextEntry(new JarEntry("m5.rc"));
            jar.write("legacy Website dialog".getBytes(StandardCharsets.US_ASCII));
            jar.closeEntry();
        }
        return output.toByteArray();
    }

    private static byte[] conpaneFiles() throws Exception {
        BufferedImage image = new BufferedImage(246, 256, BufferedImage.TYPE_INT_ARGB);
        var graphics = image.createGraphics();
        graphics.setColor(new Color(255, 0, 255, 0));
        graphics.fillRect(0, 0, image.getWidth(), image.getHeight());
        graphics.dispose();
        ByteArrayOutputStream gif = new ByteArrayOutputStream();
        ImageIO.write(image, "gif", gif);
        ByteArrayOutputStream output = new ByteArrayOutputStream();
        try (JarOutputStream jar = new JarOutputStream(output)) {
            jar.putNextEntry(new JarEntry("lp_02.gif"));
            jar.write(gif.toByteArray());
            jar.closeEntry();
        }
        return output.toByteArray();
    }

    private static byte[] nestedEntry(byte[] source, String name) throws Exception {
        try (JarInputStream jar = new JarInputStream(new ByteArrayInputStream(source))) {
            JarEntry entry;
            while ((entry = jar.getNextJarEntry()) != null) {
                if (name.equals(entry.getName())) {
                    return jar.readAllBytes();
                }
            }
        }
        throw new AssertionError("Missing nested entry " + name);
    }

    private static boolean hasOpaquePixel(BufferedImage image, int x, int y,
                                          int width, int height) {
        for (int py = y; py < y + height; py++) {
            for (int px = x; px < x + width; px++) {
                if ((image.getRGB(px, py) >>> 24) != 0) {
                    return true;
                }
            }
        }
        return false;
    }

    private static int methodCalls(byte[] source, String methodName,
                                   String ownerName, String callName) {
        int[] result = {0};
        new org.objectweb.asm.ClassReader(source).accept(new org.objectweb.asm.ClassVisitor(
                Opcodes.ASM9) {
            @Override
            public MethodVisitor visitMethod(int access, String name, String descriptor,
                                             String signature, String[] exceptions) {
                if (!methodName.equals(name)) return null;
                return new MethodVisitor(Opcodes.ASM9) {
                    @Override
                    public void visitMethodInsn(int opcode, String owner, String name,
                                                String descriptor, boolean isInterface) {
                        if (ownerName.equals(owner) && callName.equals(name)) result[0]++;
                    }
                };
            }
        }, 0);
        return result[0];
    }

    private static int fieldWrites(byte[] source, String methodName,
                                   String ownerName, String fieldName) {
        int[] result = {0};
        new org.objectweb.asm.ClassReader(source).accept(new org.objectweb.asm.ClassVisitor(
                Opcodes.ASM9) {
            @Override
            public MethodVisitor visitMethod(int access, String name, String descriptor,
                                             String signature, String[] exceptions) {
                if (!methodName.equals(name)) return null;
                return new MethodVisitor(Opcodes.ASM9) {
                    @Override
                    public void visitFieldInsn(int opcode, String owner, String name,
                                               String descriptor) {
                        if (opcode == Opcodes.PUTFIELD && ownerName.equals(owner)
                                && fieldName.equals(name)) result[0]++;
                    }
                };
            }
        }, 0);
        return result[0];
    }

    private static int fieldAccess(byte[] source, String fieldName) {
        int[] result = {-1};
        new org.objectweb.asm.ClassReader(source).accept(new org.objectweb.asm.ClassVisitor(
                Opcodes.ASM9) {
            @Override
            public org.objectweb.asm.FieldVisitor visitField(int access, String name,
                                                               String descriptor,
                                                               String signature, Object value) {
                if (fieldName.equals(name)) result[0] = access;
                return null;
            }
        }, 0);
        return result[0];
    }
}
