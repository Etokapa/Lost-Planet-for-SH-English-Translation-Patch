package lpsh.nativeclient.input;

public final class RumbleProbe {
    private RumbleProbe() {
    }

    public static void main(String[] args) throws Exception {
        double strength = args.length == 0 ? 1.0d : Double.parseDouble(args[0]);
        try (ControllerRumble rumble = ControllerRumble.open()) {
            System.out.println("backend=" + rumble.backend());
            if (!rumble.available() || !rumble.set(true, strength)) {
                throw new IllegalStateException(rumble.error());
            }
            Thread.sleep(1500);
            rumble.set(false, 0);
            System.out.println("vibration=ok");
        }
    }
}
