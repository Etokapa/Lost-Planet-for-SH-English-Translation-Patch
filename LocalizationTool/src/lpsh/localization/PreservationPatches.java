package lpsh.localization;

import org.objectweb.asm.ClassReader;
import org.objectweb.asm.ClassVisitor;
import org.objectweb.asm.ClassWriter;
import org.objectweb.asm.Label;
import org.objectweb.asm.MethodVisitor;
import org.objectweb.asm.Opcodes;

import java.io.IOException;
import java.nio.file.FileSystem;
import java.nio.file.FileSystems;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.Map;

final class PreservationPatches {
    private static final String SCENE_CLASS = "/SceneMG.class";
    private static final String GAME_CLASS = "/GameMain.class";
    private static final String SELECT_MODE_DESCRIPTOR = "(ZZ)V";
    private static final String SCENE_PROC_DESCRIPTOR = "(LCanvMain;Z)V";
    private static final String DAMAGE_DESCRIPTOR = "(I)Z";
    private static final String DEBUG_MENU_PROPERTY = "opendoja.lpsh.debugMenu";
    private static final String INVINCIBILITY_PROPERTY = "opendoja.lpsh.invincibility";
    private static final String UNLIMITED_TENG_PROPERTY = "opendoja.lpsh.unlimitedTeng";
    private static final String UNLIMITED_AMMO_PROPERTY = "opendoja.lpsh.unlimitedAmmo";

    private PreservationPatches() {}

    static void apply(Path input, Path output) throws IOException {
        Path source = input.toAbsolutePath().normalize();
        Path destination = output.toAbsolutePath().normalize();
        if (!source.equals(destination)) {
            Path parent = destination.getParent();
            if (parent != null) {
                Files.createDirectories(parent);
            }
            Files.copy(source, destination, StandardCopyOption.REPLACE_EXISTING);
        }

        try (FileSystem jar = FileSystems.newFileSystem(destination, Map.of())) {
            Path sceneClass = jar.getPath(SCENE_CLASS);
            if (!Files.isRegularFile(sceneClass)) {
                throw new IOException("Lost Planet SceneMG.class was not found in " + destination);
            }
            byte[] original = Files.readAllBytes(sceneClass);
            byte[] patched = addDebugMenuGate(exposeOnlineMenu(original));
            Files.write(sceneClass, patched);

            Path gameClass = jar.getPath(GAME_CLASS);
            if (!Files.isRegularFile(gameClass)) {
                throw new IOException("Lost Planet GameMain.class was not found in " + destination);
            }
            byte[] originalGame = Files.readAllBytes(gameClass);
            byte[] patchedGame = addTestingCheats(originalGame);
            Files.write(gameClass, patchedGame);
        }
    }

    static byte[] exposeOnlineMenu(byte[] original) throws IOException {
        if (hasSixItemMainMenu(original)) {
            return original.clone();
        }

        ClassReader reader;
        try {
            reader = new ClassReader(original);
        } catch (IllegalArgumentException exception) {
            throw new IOException("SceneMG.class is invalid", exception);
        }
        ClassWriter writer = new ClassWriter(reader, 0);
        int[] changes = {0};
        reader.accept(new ClassVisitor(Opcodes.ASM9, writer) {
            @Override
            public MethodVisitor visitMethod(int access, String name, String descriptor,
                                             String signature, String[] exceptions) {
                MethodVisitor delegate = super.visitMethod(access, name, descriptor, signature, exceptions);
                if (!"selectMode".equals(name) || !SELECT_MODE_DESCRIPTOR.equals(descriptor)) {
                    return delegate;
                }
                return new MethodVisitor(Opcodes.ASM9, delegate) {
                    private boolean awaitingMenuCountStore;

                    @Override
                    public void visitInsn(int opcode) {
                        if (changes[0] == 0 && opcode == Opcodes.ICONST_5) {
                            super.visitIntInsn(Opcodes.BIPUSH, 6);
                            awaitingMenuCountStore = true;
                            return;
                        }
                        super.visitInsn(opcode);
                    }

                    @Override
                    public void visitVarInsn(int opcode, int variable) {
                        if (awaitingMenuCountStore) {
                            if (opcode != Opcodes.ISTORE || variable != 3) {
                                throw new IllegalStateException(
                                        "Unexpected SceneMG.selectMode bytecode after the menu count");
                            }
                            changes[0]++;
                            awaitingMenuCountStore = false;
                        }
                        super.visitVarInsn(opcode, variable);
                    }
                };
            }
        }, 0);

        if (changes[0] != 1) {
            throw new IOException("Expected one Lost Planet main-menu patch, applied " + changes[0]);
        }
        byte[] patched = writer.toByteArray();
        if (!hasSixItemMainMenu(patched)) {
            throw new IOException("Lost Planet online-menu patch did not verify");
        }
        return patched;
    }

    static byte[] addDebugMenuGate(byte[] original) throws IOException {
        if (hasDebugMenuGate(original)) {
            return original.clone();
        }
        ClassReader reader;
        try {
            reader = new ClassReader(original);
        } catch (IllegalArgumentException exception) {
            throw new IOException("SceneMG.class is invalid", exception);
        }
        ClassWriter writer = new ClassWriter(reader, ClassWriter.COMPUTE_MAXS);
        int[] changes = {0};
        reader.accept(new ClassVisitor(Opcodes.ASM9, writer) {
            @Override
            public MethodVisitor visitMethod(int access, String name, String descriptor,
                                             String signature, String[] exceptions) {
                MethodVisitor delegate = super.visitMethod(access, name, descriptor, signature, exceptions);
                if (!"proc".equals(name) || !SCENE_PROC_DESCRIPTOR.equals(descriptor)) {
                    return delegate;
                }
                return new MethodVisitor(Opcodes.ASM9, delegate) {
                    @Override
                    public void visitCode() {
                        super.visitCode();
                        Label disabled = new Label();
                        injectBooleanProperty(this, DEBUG_MENU_PROPERTY);
                        super.visitJumpInsn(Opcodes.IFEQ, disabled);
                        super.visitMethodInsn(Opcodes.INVOKESTATIC, "CanvMain", "getSceneMode",
                                "()I", false);
                        super.visitInsn(Opcodes.ICONST_5);
                        super.visitJumpInsn(Opcodes.IF_ICMPNE, disabled);
                        super.visitLdcInsn(DEBUG_MENU_PROPERTY);
                        super.visitLdcInsn("false");
                        super.visitMethodInsn(Opcodes.INVOKESTATIC, "java/lang/System", "setProperty",
                                "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;", false);
                        super.visitInsn(Opcodes.POP);
                        super.visitVarInsn(Opcodes.ALOAD, 1);
                        super.visitIntInsn(Opcodes.BIPUSH, 16);
                        super.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "CanvMain", "setNewScene",
                                "(I)V", false);
                        super.visitLabel(disabled);
                        changes[0]++;
                    }
                };
            }
        }, 0);
        if (changes[0] != 1) {
            throw new IOException("Expected one Lost Planet debug-menu gate, applied " + changes[0]);
        }
        byte[] patched = writer.toByteArray();
        if (!hasDebugMenuGate(patched)) {
            throw new IOException("Lost Planet debug-menu gate did not verify");
        }
        return patched;
    }

    static byte[] addTestingCheats(byte[] original) throws IOException {
        if (hasTestingCheats(original)) {
            return original.clone();
        }

        ClassReader reader;
        try {
            reader = new ClassReader(original);
        } catch (IllegalArgumentException exception) {
            throw new IOException("GameMain.class is invalid", exception);
        }
        ClassWriter writer = new ClassWriter(reader, ClassWriter.COMPUTE_MAXS);
        int[] damageMethods = {0};
        int[] mainMethods = {0};
        reader.accept(new ClassVisitor(Opcodes.ASM9, writer) {
            @Override
            public MethodVisitor visitMethod(int access, String name, String descriptor,
                                             String signature, String[] exceptions) {
                MethodVisitor delegate = super.visitMethod(access, name, descriptor, signature, exceptions);
                if (("SubLife".equals(name) || "SubLifeVital".equals(name))
                        && DAMAGE_DESCRIPTOR.equals(descriptor)) {
                    return new MethodVisitor(Opcodes.ASM9, delegate) {
                        @Override
                        public void visitCode() {
                            super.visitCode();
                            Label normalDamage = new Label();
                            injectBooleanProperty(this, INVINCIBILITY_PROPERTY);
                            super.visitJumpInsn(Opcodes.IFEQ, normalDamage);
                            super.visitInsn(Opcodes.ICONST_0);
                            super.visitInsn(Opcodes.IRETURN);
                            super.visitLabel(normalDamage);
                            damageMethods[0]++;
                        }
                    };
                }
                if ("DriveOnMain".equals(name) && "()V".equals(descriptor)) {
                    return new MethodVisitor(Opcodes.ASM9, delegate) {
                        @Override
                        public void visitCode() {
                            super.visitCode();
                            injectUnlimitedTeng(this);
                            injectUnlimitedAmmo(this);
                            mainMethods[0]++;
                        }

                        @Override
                        public void visitInsn(int opcode) {
                            if (opcode == Opcodes.RETURN) {
                                injectUnlimitedTeng(this);
                                injectUnlimitedAmmo(this);
                            }
                            super.visitInsn(opcode);
                        }
                    };
                }
                return delegate;
            }
        }, 0);

        if (damageMethods[0] != 2 || mainMethods[0] != 1) {
            throw new IOException("Expected two damage methods and one main-loop method, patched "
                    + damageMethods[0] + " and " + mainMethods[0]);
        }
        byte[] patched = writer.toByteArray();
        if (!hasTestingCheats(patched)) {
            throw new IOException("Lost Planet testing-cheat patch did not verify");
        }
        return patched;
    }

    private static void injectUnlimitedTeng(MethodVisitor visitor) {
        Label disabled = new Label();
        Label noVital = new Label();
        injectBooleanProperty(visitor, UNLIMITED_TENG_PROPERTY);
        visitor.visitJumpInsn(Opcodes.IFEQ, disabled);

        setIntegerField(visitor, "GameMain", "playerHeat", 999000);
        setIntegerField(visitor, "GameMain", "playerHeatMax", 999000);

        visitor.visitVarInsn(Opcodes.ALOAD, 0);
        visitor.visitFieldInsn(Opcodes.GETFIELD, "GameMain", "pRideVital", "LSVitalElem;");
        visitor.visitJumpInsn(Opcodes.IFNULL, noVital);
        setRideVitalIntegerField(visitor, "heat", 999000);
        setRideVitalIntegerField(visitor, "heatMax", 999000);
        visitor.visitLabel(noVital);
        visitor.visitLabel(disabled);
    }

    private static void injectUnlimitedAmmo(MethodVisitor visitor) {
        Label disabled = new Label();
        injectBooleanProperty(visitor, UNLIMITED_AMMO_PROPERTY);
        visitor.visitJumpInsn(Opcodes.IFEQ, disabled);
        for (int index = 0; index < 3; index++) {
            setWeaponAmmo(visitor, index, "nRestBullets");
        }
        Label noVital = new Label();
        visitor.visitVarInsn(Opcodes.ALOAD, 0);
        visitor.visitFieldInsn(Opcodes.GETFIELD, "GameMain", "pRideVital", "LSVitalElem;");
        visitor.visitJumpInsn(Opcodes.IFNULL, noVital);
        for (int index = 0; index < 2; index++) {
            setRideVitalWeaponAmmo(visitor, index);
        }
        visitor.visitLabel(noVital);
        visitor.visitLabel(disabled);
    }

    private static void injectBooleanProperty(MethodVisitor visitor, String property) {
        visitor.visitLdcInsn("true");
        visitor.visitLdcInsn(property);
        visitor.visitMethodInsn(Opcodes.INVOKESTATIC, "java/lang/System", "getProperty",
                "(Ljava/lang/String;)Ljava/lang/String;", false);
        visitor.visitMethodInsn(Opcodes.INVOKEVIRTUAL, "java/lang/String", "equals",
                "(Ljava/lang/Object;)Z", false);
    }

    private static void setWeaponAmmo(MethodVisitor visitor, int index, String field) {
        visitor.visitVarInsn(Opcodes.ALOAD, 0);
        visitor.visitFieldInsn(Opcodes.GETFIELD, "GameMain", "playerWeapons", "[LSPlayerWeapon;");
        visitor.visitInsn(Opcodes.ICONST_0 + index);
        visitor.visitInsn(Opcodes.AALOAD);
        visitor.visitIntInsn(Opcodes.SIPUSH, 999);
        visitor.visitFieldInsn(Opcodes.PUTFIELD, "SPlayerWeapon", field, "I");
    }

    private static void setRideVitalWeaponAmmo(MethodVisitor visitor, int index) {
        visitor.visitVarInsn(Opcodes.ALOAD, 0);
        visitor.visitFieldInsn(Opcodes.GETFIELD, "GameMain", "pRideVital", "LSVitalElem;");
        visitor.visitFieldInsn(Opcodes.GETFIELD, "SVitalElem", "takeWeapons", "[LSPlayerWeapon;");
        visitor.visitInsn(Opcodes.ICONST_0 + index);
        visitor.visitInsn(Opcodes.AALOAD);
        visitor.visitIntInsn(Opcodes.SIPUSH, 999);
        visitor.visitFieldInsn(Opcodes.PUTFIELD, "SPlayerWeapon", "nRestBullets", "I");
    }

    private static void setIntegerField(MethodVisitor visitor, String owner, String field, int value) {
        visitor.visitVarInsn(Opcodes.ALOAD, 0);
        visitor.visitLdcInsn(value);
        visitor.visitFieldInsn(Opcodes.PUTFIELD, owner, field, "I");
    }

    private static void setRideVitalIntegerField(MethodVisitor visitor, String field, int value) {
        visitor.visitVarInsn(Opcodes.ALOAD, 0);
        visitor.visitFieldInsn(Opcodes.GETFIELD, "GameMain", "pRideVital", "LSVitalElem;");
        visitor.visitLdcInsn(value);
        visitor.visitFieldInsn(Opcodes.PUTFIELD, "SVitalElem", field, "I");
    }

    private static boolean hasTestingCheats(byte[] data) throws IOException {
        boolean[] invincibility = {false};
        boolean[] unlimitedTeng = {false};
        boolean[] unlimitedAmmo = {false};
        try {
            new ClassReader(data).accept(new ClassVisitor(Opcodes.ASM9) {
                @Override
                public MethodVisitor visitMethod(int access, String name, String descriptor,
                                                 String signature, String[] exceptions) {
                    return new MethodVisitor(Opcodes.ASM9) {
                        @Override
                        public void visitLdcInsn(Object value) {
                            if (INVINCIBILITY_PROPERTY.equals(value)) {
                                invincibility[0] = true;
                            } else if (UNLIMITED_TENG_PROPERTY.equals(value)) {
                                unlimitedTeng[0] = true;
                            } else if (UNLIMITED_AMMO_PROPERTY.equals(value)) {
                                unlimitedAmmo[0] = true;
                            }
                        }
                    };
                }
            }, ClassReader.SKIP_DEBUG | ClassReader.SKIP_FRAMES);
        } catch (IllegalArgumentException exception) {
            throw new IOException("Could not verify GameMain.class", exception);
        }
        return invincibility[0] && unlimitedTeng[0] && unlimitedAmmo[0];
    }

    private static boolean hasSixItemMainMenu(byte[] data) throws IOException {
        boolean[] found = {false};
        try {
            new ClassReader(data).accept(new ClassVisitor(Opcodes.ASM9) {
                @Override
                public MethodVisitor visitMethod(int access, String name, String descriptor,
                                                 String signature, String[] exceptions) {
                    if (!"selectMode".equals(name) || !SELECT_MODE_DESCRIPTOR.equals(descriptor)) {
                        return null;
                    }
                    return new MethodVisitor(Opcodes.ASM9) {
                        private boolean previousWasSix;

                        @Override
                        public void visitIntInsn(int opcode, int operand) {
                            previousWasSix = opcode == Opcodes.BIPUSH && operand == 6;
                        }

                        @Override
                        public void visitVarInsn(int opcode, int variable) {
                            if (previousWasSix && opcode == Opcodes.ISTORE && variable == 3) {
                                found[0] = true;
                            }
                            previousWasSix = false;
                        }

                        @Override
                        public void visitInsn(int opcode) {
                            previousWasSix = false;
                        }

                        @Override
                        public void visitMethodInsn(int opcode, String owner, String methodName,
                                                    String methodDescriptor, boolean isInterface) {
                            previousWasSix = false;
                        }

                        @Override
                        public void visitFieldInsn(int opcode, String owner, String fieldName,
                                                   String fieldDescriptor) {
                            previousWasSix = false;
                        }

                        @Override
                        public void visitJumpInsn(int opcode, org.objectweb.asm.Label label) {
                            previousWasSix = false;
                        }
                    };
                }
            }, ClassReader.SKIP_DEBUG | ClassReader.SKIP_FRAMES);
        } catch (IllegalArgumentException exception) {
            throw new IOException("Could not verify SceneMG.class", exception);
        }
        return found[0];
    }

    private static boolean hasDebugMenuGate(byte[] data) throws IOException {
        boolean[] found = {false};
        try {
            new ClassReader(data).accept(new ClassVisitor(Opcodes.ASM9) {
                @Override
                public MethodVisitor visitMethod(int access, String name, String descriptor,
                                                 String signature, String[] exceptions) {
                    if (!"proc".equals(name) || !SCENE_PROC_DESCRIPTOR.equals(descriptor)) {
                        return null;
                    }
                    return new MethodVisitor(Opcodes.ASM9) {
                        @Override
                        public void visitLdcInsn(Object value) {
                            if (DEBUG_MENU_PROPERTY.equals(value)) {
                                found[0] = true;
                            }
                        }
                    };
                }
            }, ClassReader.SKIP_DEBUG | ClassReader.SKIP_FRAMES);
        } catch (IllegalArgumentException exception) {
            throw new IOException("Could not verify SceneMG.class", exception);
        }
        return found[0];
    }
}
