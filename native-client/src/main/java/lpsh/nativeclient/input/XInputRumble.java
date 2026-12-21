package lpsh.nativeclient.input;

import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SymbolLookup;
import java.lang.foreign.ValueLayout;
import java.lang.invoke.MethodHandle;

public final class XInputRumble implements AutoCloseable {
    private final Arena arena;
    private final MethodHandle setState;
    private boolean active;
    private double lastStrength = -1;

    private XInputRumble(Arena arena, MethodHandle setState) {
        this.arena = arena;
        this.setState = setState;
    }

    public static XInputRumble open() {
        if (!System.getProperty("os.name", "").toLowerCase().contains("windows")) {
            return new XInputRumble(null, null);
        }
        for (String library : new String[]{"XInput1_4.dll", "XInput9_1_0.dll"}) {
            Arena arena = Arena.ofShared();
            try {
                SymbolLookup lookup = SymbolLookup.libraryLookup(library, arena);
                MemorySegment symbol = lookup.find("XInputSetState").orElseThrow();
                MethodHandle handle = Linker.nativeLinker().downcallHandle(symbol,
                        FunctionDescriptor.of(ValueLayout.JAVA_INT,
                                ValueLayout.JAVA_INT, ValueLayout.ADDRESS));
                return new XInputRumble(arena, handle);
            } catch (Throwable ignored) {
                arena.close();
            }
        }
        return new XInputRumble(null, null);
    }

    public boolean available() {
        return setState != null;
    }

    public void set(boolean enabled, double strength) {
        double requestedStrength = Math.max(0, Math.min(1, strength));
        if (setState == null || active == enabled
                && (!enabled || Math.abs(requestedStrength - lastStrength) < 0.001)) {
            return;
        }
        active = enabled;
        lastStrength = requestedStrength;
        try (Arena call = Arena.ofConfined()) {
            MemorySegment vibration = call.allocate(4, 2);
            int magnitude = enabled ? (int) Math.round(65_535 * requestedStrength) : 0;
            vibration.set(ValueLayout.JAVA_SHORT, 0, (short) magnitude);
            vibration.set(ValueLayout.JAVA_SHORT, 2, (short) magnitude);
            int result = (int) setState.invokeExact(0, vibration);
            if (result != 0) {
                active = false;
            }
        } catch (Throwable ignored) {
            active = false;
        }
    }

    @Override
    public void close() {
        set(false, 0);
        if (arena != null) {
            arena.close();
        }
    }
}
