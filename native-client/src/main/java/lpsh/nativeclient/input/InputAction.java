package lpsh.nativeclient.input;

public enum InputAction {
    UP("D-Pad Up"),
    DOWN("D-Pad Down"),
    LEFT("D-Pad Left"),
    RIGHT("D-Pad Right"),
    SELECT("Confirm"),
    CLEAR("Clear / Back"),
    SOFT_1("L Soft Key"),
    SOFT_2("R Soft Key"),
    DIGIT_0("0 — A: Attack / B: Aim"),
    DIGIT_1("1"),
    DIGIT_2("2 — B: Turn Left"),
    DIGIT_3("3"),
    DIGIT_4("4 — B: Change Mode"),
    DIGIT_5("5 — A: Grenade / B: Quick Turn"),
    DIGIT_6("6 — A: Change Mode / B: Camera"),
    DIGIT_7("7 — A: Quick Turn / B: Reload"),
    DIGIT_8("8 — A: Reload / B: Turn Right"),
    DIGIT_9("9 — A: Aim / B: Anchor"),
    ASTERISK("* — A: Anchor / B: Grenade"),
    POUND("# — A: Camera / B: Attack");

    private final String displayName;

    InputAction(String displayName) {
        this.displayName = displayName;
    }

    public String displayName() {
        return displayName;
    }
}
