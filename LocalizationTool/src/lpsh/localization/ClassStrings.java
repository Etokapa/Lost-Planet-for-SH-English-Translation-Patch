package lpsh.localization;

import org.objectweb.asm.ClassReader;
import org.objectweb.asm.ClassVisitor;
import org.objectweb.asm.ClassWriter;
import org.objectweb.asm.FieldVisitor;
import org.objectweb.asm.MethodVisitor;
import org.objectweb.asm.Opcodes;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

final class ClassStrings {
    record Literal(int constantPoolIndex, int utfIndex, String value) {}
    record Parsed(byte[] original, List<Literal> literals) {}

    private ClassStrings() {}

    static Parsed parse(byte[] data) throws IOException {
        List<Literal> literals = new ArrayList<>();
        int[] ordinal = {1};
        try {
            new ClassReader(data).accept(new ClassVisitor(Opcodes.ASM9) {
                @Override
                public FieldVisitor visitField(int access, String name, String descriptor,
                                               String signature, Object value) {
                    if (value instanceof String text) {
                        int index = ordinal[0]++;
                        literals.add(new Literal(index, index, text));
                    }
                    return null;
                }

                @Override
                public MethodVisitor visitMethod(int access, String name, String descriptor,
                                                 String signature, String[] exceptions) {
                    return new MethodVisitor(Opcodes.ASM9) {
                        @Override
                        public void visitLdcInsn(Object value) {
                            if (value instanceof String text) {
                                int index = ordinal[0]++;
                                literals.add(new Literal(index, index, text));
                            }
                        }
                    };
                }
            }, ClassReader.SKIP_DEBUG | ClassReader.SKIP_FRAMES);
        } catch (IllegalArgumentException exception) {
            throw new IOException("Invalid class file", exception);
        }
        return new Parsed(data.clone(), List.copyOf(literals));
    }

    static byte[] replace(Parsed parsed, Map<Integer, String> replacements) throws IOException {
        if (replacements.isEmpty()) {
            return parsed.original().clone();
        }
        try {
            ClassReader reader = new ClassReader(parsed.original());
            ClassWriter writer = new ClassWriter(reader, 0);
            int[] ordinal = {1};
            reader.accept(new ClassVisitor(Opcodes.ASM9, writer) {
                @Override
                public FieldVisitor visitField(int access, String name, String descriptor,
                                               String signature, Object value) {
                    Object replaced = value;
                    if (value instanceof String) {
                        replaced = replacements.getOrDefault(ordinal[0]++, (String) value);
                    }
                    return super.visitField(access, name, descriptor, signature, replaced);
                }

                @Override
                public MethodVisitor visitMethod(int access, String name, String descriptor,
                                                 String signature, String[] exceptions) {
                    MethodVisitor delegate = super.visitMethod(access, name, descriptor, signature, exceptions);
                    return new MethodVisitor(Opcodes.ASM9, delegate) {
                        @Override
                        public void visitLdcInsn(Object value) {
                            Object replaced = value;
                            if (value instanceof String) {
                                replaced = replacements.getOrDefault(ordinal[0]++, (String) value);
                            }
                            super.visitLdcInsn(replaced);
                        }
                    };
                }
            }, 0);
            return writer.toByteArray();
        } catch (IllegalArgumentException exception) {
            throw new IOException("Could not rewrite class string literals", exception);
        }
    }

    static boolean looksUserFacing(String value) {
        if (value == null || value.isBlank() || value.length() > 512) return false;
        boolean japanese = value.codePoints().anyMatch(c ->
                (c >= 0x3040 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff));
        if (japanese) return true;
        if (!value.contains(" ")) return false;
        String lower = value.toLowerCase(java.util.Locale.ROOT);
        return !lower.contains("http://") && !lower.contains("https://")
                && !lower.endsWith(".class") && !lower.endsWith(".java")
                && !value.contains("__") && !value.contains("@ ");
    }
}
