package lpsh.nativeclient.legacy;

import lpsh.nativeclient.platform.DiagnosticLog;
import org.objectweb.asm.ClassReader;
import org.objectweb.asm.ClassVisitor;
import org.objectweb.asm.ClassWriter;
import org.objectweb.asm.MethodVisitor;
import org.objectweb.asm.Opcodes;

import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.nio.charset.Charset;
import java.util.Enumeration;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.jar.JarEntry;
import java.util.jar.JarFile;
import java.util.jar.JarOutputStream;

final class NativeGamePatcher {
    private static final String GRAPHICS = "com/nttdocomo/ui/Graphics";
    private static final String GRAPHICS_3D = "com/nttdocomo/ui/graphics3d/Graphics3D";
    private static final String TUNING = "lpsh/nativeclient/settings/RuntimeTuning";
    private static final String COOP = "lpsh/nativeclient/core/coop/CoopGameBridge";
    private static final String COOP_MENU = "lpsh/nativeclient/core/coop/NativeCoopMenu";
    private static final String HISTORY_MENU =
            "lpsh/nativeclient/history/NativeMatchHistoryMenu";
    private static final String HISTORY_RECORDER =
            "lpsh/nativeclient/history/MatchHistoryRecorder";
    private static final String HUD_FIX = "lpsh/nativeclient/legacy/NativeHudFix";
    private static final String VERSUS_MATCH =
            "lpsh/nativeclient/online/NativeVersusMatch";
    private static final Charset CP932 = Charset.forName("windows-31j");

    private NativeGamePatcher() {
    }

    static void apply(Path gameJar, DiagnosticLog log) throws IOException {
        Path output = gameJar.resolveSibling(gameJar.getFileName() + ".native.tmp");
        AtomicInteger patchedCalls = new AtomicInteger();
        AtomicInteger coopHooks = new AtomicInteger();
        AtomicInteger coopMenuHooks = new AtomicInteger();
        AtomicInteger coopResources = new AtomicInteger();
        AtomicInteger historyHooks = new AtomicInteger();
        AtomicInteger hudHooks = new AtomicInteger();
        AtomicInteger p2pVolatileFields = new AtomicInteger();
        try (JarFile input = new JarFile(gameJar.toFile());
             JarOutputStream jar = new JarOutputStream(Files.newOutputStream(output))) {
            Enumeration<JarEntry> entries = input.entries();
            while (entries.hasMoreElements()) {
                JarEntry sourceEntry = entries.nextElement();
                JarEntry destinationEntry = new JarEntry(sourceEntry.getName());
                destinationEntry.setTime(sourceEntry.getTime());
                jar.putNextEntry(destinationEntry);
                if (!sourceEntry.isDirectory()) {
                    try (InputStream stream = input.getInputStream(sourceEntry)) {
                        byte[] bytes = stream.readAllBytes();
                        if (sourceEntry.getName().endsWith(".class")) {
                            bytes = patchClass(bytes, patchedCalls, coopHooks, coopMenuHooks,
                                    historyHooks, hudHooks, p2pVolatileFields);
                        } else if ("lp_p2pmenu.txt".equals(sourceEntry.getName())) {
                            bytes = patchCoopOnlineDescription(bytes, coopResources);
                        }
                        jar.write(bytes);
                    }
                }
                jar.closeEntry();
            }
        } catch (Throwable exception) {
            Files.deleteIfExists(output);
            throw exception;
        }
        Files.move(output, gameJar, StandardCopyOption.REPLACE_EXISTING);
        log.write("Native game tuning hooks installed fovCalls=" + patchedCalls.get());
        log.write("Native co-op game hooks installed calls=" + coopHooks.get());
        log.write("Native co-op Online Play hooks=" + coopMenuHooks.get()
                + " resources=" + coopResources.get());
        log.write("Native match-history hooks installed calls=" + historyHooks.get());
        log.write("Native landscape HUD hooks installed calls=" + hudHooks.get());
        log.write("Native P2P visibility fields patched=" + p2pVolatileFields.get());
    }

    private static byte[] patchClass(byte[] source, AtomicInteger patchedCalls,
                                     AtomicInteger coopHooks,
                                     AtomicInteger coopMenuHooks,
                                     AtomicInteger historyHooks,
                                     AtomicInteger hudHooks,
                                     AtomicInteger p2pVolatileFields) {
        ClassReader reader = new ClassReader(source);
        boolean gameMain = "GameMain".equals(reader.getClassName());
        boolean hudManager = "Mgr3d".equals(reader.getClassName());
        boolean sceneManager = "SceneMG".equals(reader.getClassName());
        boolean onlineMenu = "Helpetc".equals(reader.getClassName());
        boolean p2pManager = "P2PMgr".equals(reader.getClassName());
        boolean canvasMain = "CanvMain".equals(reader.getClassName());
        ClassWriter writer = new ClassWriter(reader, ClassWriter.COMPUTE_MAXS);
        ClassVisitor visitor = new ClassVisitor(Opcodes.ASM9, writer) {
            @Override
            public org.objectweb.asm.FieldVisitor visitField(int access, String name,
                                                               String descriptor,
                                                               String signature, Object value) {
                if (p2pManager && ("NowStatus".equals(name) || "isRun".equals(name))) {
                    access |= Opcodes.ACC_VOLATILE;
                    p2pVolatileFields.incrementAndGet();
                }
                return super.visitField(access, name, descriptor, signature, value);
            }

            @Override
            public MethodVisitor visitMethod(int access, String name, String descriptor,
                                             String signature, String[] exceptions) {
                if (canvasMain && "synchro".equals(name) && "()V".equals(descriptor)) {
                    MethodVisitor timing = super.visitMethod(access, name, descriptor, signature, exceptions);
                    timing.visitCode();
                    timing.visitMethodInsn(Opcodes.INVOKESTATIC,
                            "lpsh/nativeclient/input/LegacyLoopTiming", "waitForTick", "()V", false);
                    timing.visitInsn(Opcodes.RETURN);
                    timing.visitMaxs(0, 0);
                    timing.visitEnd();
                    return null;
                }
                if (canvasMain && "()V".equals(descriptor)
                        && ("createButtonThread".equals(name) || "getButtonParam".equals(name))) {
                    MethodVisitor replacement = super.visitMethod(access, name, descriptor, signature, exceptions);
                    replacement.visitCode();
                    if ("getButtonParam".equals(name)) {
                        replacement.visitVarInsn(Opcodes.ALOAD, 0);
                        replacement.visitMethodInsn(Opcodes.INVOKESTATIC,
                                "lpsh/nativeclient/input/LegacyInputBuffer", "consumeInto",
                                "(Ljava/lang/Object;)V", false);
                    }
                    replacement.visitInsn(Opcodes.RETURN);
                    replacement.visitMaxs(1, 1);
                    replacement.visitEnd();
                    return null;
                }
                MethodVisitor target = super.visitMethod(access, name, descriptor, signature, exceptions);
                return new MethodVisitor(Opcodes.ASM9, target) {
                    private final boolean coopTick = gameMain && "GameProc".equals(name)
                            && "(Z)V".equals(descriptor);
                    private final boolean coopEnemyClear = gameMain
                            && "OllEnemyDeadCheck".equals(name)
                            && "()V".equals(descriptor);
                    private final boolean coopMenu = sceneManager
                            && "selectModeDraw".equals(name) && "(Z)V".equals(descriptor);
                    private final boolean coopOnline = onlineMenu
                            && "DriveAppCall".equals(name) && "()V".equals(descriptor);
                    private final boolean historyDrive = onlineMenu
                            && "DriveOnOnLineMode".equals(name) && "()V".equals(descriptor);
                    private final boolean historyDraw = onlineMenu
                            && "DrawOnOnLineMode".equals(name) && "()V".equals(descriptor);
                    private final boolean versusResult = onlineMenu
                            && "SetReslutPoint".equals(name) && "(III)V".equals(descriptor);
                    private final boolean gameStart = gameMain && "GameToMain".equals(name)
                            && descriptor.startsWith("(IIIII");
                    private final boolean missionComplete = gameMain
                            && "DrawOnMissionComplete".equals(name) && "()V".equals(descriptor);
                    private final boolean missionFailed = gameMain
                            && "DrawOnMissionFailed".equals(name) && "()V".equals(descriptor);
                    private final boolean cyMessageDraw = hudManager
                            && "DrawCyMess".equals(name) && "()V".equals(descriptor);
                    private final boolean cyMessageInit = hudManager
                            && "InitCyMessage".equals(name) && descriptor.endsWith(")V");
                    private final boolean freeMatchingDraw = onlineMenu
                            && "DrawOnFree".equals(name) && "()V".equals(descriptor);
                    private final boolean freeMatchingDrive = onlineMenu
                            && "DriveOnFree".equals(name) && "(Z)V".equals(descriptor);
                    private boolean cyDebugX;
                    private boolean cyDebugCoordinates;
                    private boolean p2pHostDebugString;

                    @Override
                    public void visitCode() {
                        super.visitCode();
                        if (gameMain && "DriveEnemyForCollisionCommon".equals(name) && "()V".equals(descriptor)) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP,
                                    "beforeEnemyDamage", "(Ljava/lang/Object;)V", false);
                            coopHooks.incrementAndGet();
                        }
                        if (freeMatchingDrive) {
                            org.objectweb.asm.Label legacyMatching =
                                    new org.objectweb.asm.Label();
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitVarInsn(Opcodes.ILOAD, 1);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, VERSUS_MATCH,
                                    "connectIfReady", "(Ljava/lang/Object;Z)Z", false);
                            super.visitJumpInsn(Opcodes.IFEQ, legacyMatching);
                            super.visitInsn(Opcodes.RETURN);
                            super.visitLabel(legacyMatching);
                            coopMenuHooks.incrementAndGet();
                        }
                        if (cyMessageDraw || cyMessageInit) {
                            org.objectweb.asm.Label continueMessage =
                                    new org.objectweb.asm.Label();
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, HUD_FIX,
                                    "suppressCompetitiveMessage",
                                    "(Ljava/lang/Object;)Z", false);
                            super.visitJumpInsn(Opcodes.IFEQ, continueMessage);
                            super.visitInsn(Opcodes.RETURN);
                            super.visitLabel(continueMessage);
                            hudHooks.incrementAndGet();
                        }
                        if (coopTick) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP,
                                    "preTick", "(Ljava/lang/Object;)V", false);
                            coopHooks.incrementAndGet();
                        }
                        if (coopEnemyClear) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP,
                                    "beginEnemyClearCheck", "(Ljava/lang/Object;)V", false);
                            coopHooks.incrementAndGet();
                        }
                        if (coopOnline) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP_MENU,
                                    "openOnline", "(Ljava/lang/Object;)V", false);
                            super.visitInsn(Opcodes.RETURN);
                            coopMenuHooks.incrementAndGet();
                        }
                        if (historyDrive || historyDraw) {
                            org.objectweb.asm.Label normal = new org.objectweb.asm.Label();
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, HISTORY_MENU,
                                    historyDrive ? "driveIfOpen" : "drawIfOpen",
                                    "(Ljava/lang/Object;)Z", false);
                            super.visitJumpInsn(Opcodes.IFEQ, normal);
                            super.visitInsn(Opcodes.RETURN);
                            super.visitLabel(normal);
                            historyHooks.incrementAndGet();
                        }
                        if (versusResult) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitVarInsn(Opcodes.ILOAD, 1);
                            super.visitVarInsn(Opcodes.ILOAD, 2);
                            super.visitVarInsn(Opcodes.ILOAD, 3);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, HISTORY_RECORDER,
                                    "recordVersus", "(Ljava/lang/Object;III)V", false);
                            historyHooks.incrementAndGet();
                        }
                        if (gameStart) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, HISTORY_RECORDER,
                                    "beginGame", "(Ljava/lang/Object;)V", false);
                            historyHooks.incrementAndGet();
                        }
                    }

                    @Override
                    public void visitLdcInsn(Object value) {
                        if (freeMatchingDraw && "P2PHOST_".equals(value)) {
                            p2pHostDebugString = true;
                        }
                        if (onlineMenu && "FRIEND CALL".equals(value)) {
                            super.visitLdcInsn("CO-OP CAMPAIGN");
                            coopMenuHooks.incrementAndGet();
                        } else {
                            super.visitLdcInsn(value);
                        }
                    }

                    @Override
                    public void visitInsn(int opcode) {
                        if (coopTick && opcode == Opcodes.RETURN) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP,
                                    "postTick", "(Ljava/lang/Object;)V", false);
                            coopHooks.incrementAndGet();
                        }
                        if (coopEnemyClear && opcode == Opcodes.RETURN) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP,
                                    "endEnemyClearCheck", "(Ljava/lang/Object;)V", false);
                            coopHooks.incrementAndGet();
                        }
                        if ((missionComplete || missionFailed) && opcode == Opcodes.RETURN) {
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, HISTORY_RECORDER,
                                    missionComplete ? "recordCoopSuccess" : "recordCoopFailure",
                                    "(Ljava/lang/Object;)V", false);
                            historyHooks.incrementAndGet();
                        }
                        super.visitInsn(opcode);
                    }

                    @Override
                    public void visitMethodInsn(int opcode, String owner, String methodName,
                                                String methodDescriptor, boolean isInterface) {
                        if (coopTick && "GameMain".equals(owner)
                                && "Draw".equals(methodName)
                                && "(Z)V".equals(methodDescriptor)) {
                            // The original Data Post state machine cannot be entered
                            // without a live Data Post object. Override only the player
                            // motion immediately before drawing the revive animation.
                            super.visitVarInsn(Opcodes.ALOAD, 0);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP,
                                    "applyReviveAnimation", "(Ljava/lang/Object;)V", false);
                            coopHooks.incrementAndGet();
                        }
                        if (freeMatchingDraw && p2pHostDebugString
                                && opcode == Opcodes.INVOKEVIRTUAL
                                && GRAPHICS.equals(owner) && "drawString".equals(methodName)
                                && "(Ljava/lang/String;II)V".equals(methodDescriptor)) {
                            super.visitInsn(Opcodes.POP);
                            super.visitInsn(Opcodes.POP);
                            super.visitInsn(Opcodes.POP);
                            super.visitInsn(Opcodes.POP);
                            p2pHostDebugString = false;
                            hudHooks.incrementAndGet();
                            return;
                        }
                        if (cyMessageDraw && opcode == Opcodes.INVOKESTATIC
                                && "AppGB".equals(owner) && "SET".equals(methodName)
                                && "()V".equals(methodDescriptor)) {
                            // Remove the keypad-driven debug coordinate editor.
                            hudHooks.incrementAndGet();
                            return;
                        }
                        if (cyMessageDraw && cyDebugCoordinates
                                && opcode == Opcodes.INVOKEVIRTUAL
                                && GRAPHICS.equals(owner) && "drawImage".equals(methodName)
                                && "(Lcom/nttdocomo/ui/Image;IIIIII)V".equals(methodDescriptor)) {
                            // Remove the extra full window drawn at AppGB.iF/iW. The real
                            // open/message/close animation immediately following it remains.
                            for (int index = 0; index < 4; index++) {
                                super.visitInsn(Opcodes.POP2);
                            }
                            cyDebugCoordinates = false;
                            hudHooks.incrementAndGet();
                            return;
                        }
                        if (coopMenu && opcode == Opcodes.INVOKEVIRTUAL
                                && "SceneMG".equals(owner)
                                && "SwitchMainScene".equals(methodName)
                                && "(II)V".equals(methodDescriptor)) {
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, COOP_MENU,
                                    "switchMainScene",
                                    "(Ljava/lang/Object;II)V", false);
                            coopMenuHooks.incrementAndGet();
                            return;
                        }
                        if ((GRAPHICS.equals(owner) || GRAPHICS_3D.equals(owner))
                                && "setPerspectiveView".equals(methodName)
                                && "(FFF)V".equals(methodDescriptor)) {
                            super.visitMethodInsn(Opcodes.INVOKESTATIC, TUNING,
                                    "fov", "(F)F", false);
                            patchedCalls.incrementAndGet();
                        }
                        super.visitMethodInsn(opcode, owner, methodName, methodDescriptor, isInterface);
                    }

                    @Override
                    public void visitFieldInsn(int opcode, String owner, String fieldName,
                                               String fieldDescriptor) {
                        if (gameMain && opcode == Opcodes.PUTFIELD && "SEnemyElem".equals(owner)
                                && "isRead".equals(fieldName) && "Z".equals(fieldDescriptor)) {
                            super.visitInsn(Opcodes.DUP2);
                            super.visitMethodInsn(Opcodes.INVOKESTATIC,
                                    "lpsh/nativeclient/core/coop/EnemyInstances", "beforeReadChange",
                                    "(Ljava/lang/Object;Z)V", false);
                        }
                        if (cyMessageDraw && opcode == Opcodes.PUTFIELD
                                && "Mgr3d".equals(owner)
                                && "isCyMessageScene".equals(fieldName)
                                && "I".equals(fieldDescriptor)) {
                            // This debug assignment pinned the animation to frame 2 forever.
                            super.visitInsn(Opcodes.POP2);
                            hudHooks.incrementAndGet();
                            return;
                        }
                        if (cyMessageDraw && opcode == Opcodes.GETSTATIC
                                && "AppGB".equals(owner) && "iF".equals(fieldName)) {
                            cyDebugX = true;
                        } else if (cyMessageDraw && cyDebugX && opcode == Opcodes.GETSTATIC
                                && "AppGB".equals(owner) && "iW".equals(fieldName)) {
                            cyDebugCoordinates = true;
                            cyDebugX = false;
                        }
                        super.visitFieldInsn(opcode, owner, fieldName, fieldDescriptor);
                    }
                };
            }
        };
        reader.accept(visitor, 0);
        return writer.toByteArray();
    }

    private static byte[] patchCoopOnlineDescription(byte[] source,
                                                      AtomicInteger patched) {
        String text = new String(source, CP932);
        String newline = text.contains("\r\n") ? "\r\n" : "\n";
        String[] lines = text.split("\\r?\\n", -1);
        if (lines.length < 11) {
            return source;
        }
        lines[6] = "Play the campaign";
        lines[7] = "together over direct IP.";
        lines[8] = "Both players select";
        lines[9] = "the same mission.";
        lines[10] = " ";
        patched.incrementAndGet();
        return String.join(newline, lines).getBytes(CP932);
    }
}
