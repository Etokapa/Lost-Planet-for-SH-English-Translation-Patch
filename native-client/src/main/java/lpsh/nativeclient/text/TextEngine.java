package lpsh.nativeclient.text;

import org.lwjgl.system.MemoryStack;
import org.lwjgl.util.freetype.FreeType;
import org.lwjgl.util.harfbuzz.HarfBuzz;

import org.lwjgl.PointerBuffer;

public final class TextEngine implements AutoCloseable {
    private final long freeType;
    private final String harfBuzzVersion;

    public TextEngine() {
        try (MemoryStack stack = MemoryStack.stackPush()) {
            PointerBuffer library = stack.mallocPointer(1);
            int result = FreeType.FT_Init_FreeType(library);
            if (result != 0) {
                throw new IllegalStateException("FreeType initialization failed: " + result);
            }
            freeType = library.get(0);
        }
        harfBuzzVersion = HarfBuzz.hb_version_string();
    }

    public long freeTypeLibrary() {
        return freeType;
    }

    public String harfBuzzVersion() {
        return harfBuzzVersion;
    }

    @Override
    public void close() {
        FreeType.FT_Done_FreeType(freeType);
    }
}
