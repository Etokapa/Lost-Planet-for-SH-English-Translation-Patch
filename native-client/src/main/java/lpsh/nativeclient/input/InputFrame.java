package lpsh.nativeclient.input;

import java.util.EnumSet;

public record InputFrame(EnumSet<InputAction> down, EnumSet<InputAction> pressed) {
    public InputFrame {
        down = down.clone();
        pressed = pressed.clone();
    }

    public boolean down(InputAction action) {
        return down.contains(action);
    }

    public boolean pressed(InputAction action) {
        return pressed.contains(action);
    }

    public InputFrame without(InputAction action) {
        EnumSet<InputAction> remainingDown = down.clone();
        EnumSet<InputAction> remainingPressed = pressed.clone();
        remainingDown.remove(action);
        remainingPressed.remove(action);
        return new InputFrame(remainingDown, remainingPressed);
    }
}
