package lpsh.nativeclient.core.coop;

public final class RevivalSystem {
    public boolean update(PlayerState reviver, PlayerState target,
                          boolean swapPickupPressed, boolean inRange) {
        if (reviver == null || target == null || reviver.incapacitated()
                || !target.incapacitated() || !swapPickupPressed || !inRange) {
            return false;
        }
        target.revive();
        return true;
    }

    public static boolean missionFailed(PlayerState first, PlayerState second) {
        return first != null && second != null
                && first.incapacitated() && second.incapacitated();
    }

    public static boolean missionCanComplete(PlayerState first, PlayerState second) {
        return first != null && second != null
                && (!first.incapacitated() || !second.incapacitated());
    }
}
