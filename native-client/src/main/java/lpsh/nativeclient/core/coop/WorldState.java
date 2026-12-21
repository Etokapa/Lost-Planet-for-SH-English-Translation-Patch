package lpsh.nativeclient.core.coop;

/**
 * Host-authoritative campaign state. Player inventories and loose pickups are
 * deliberately absent: each player owns those independently.
 */
public record WorldState(
        long sequence,
        int area,
        int mission,
        int eventFlags,
        int gameFrame,
        int nextScene,
        long randomSeed,
        int randomAdd,
        long randomValueBase,
        int randomValue,
        boolean missionSuccess,
        boolean nextStage,
        Entity[] enemies,
        Entity[] bullets,
        Entity[] grenades,
        Entity[] vehicles,
        Entity[] missionObjects) {

    public record Entity(int flags, int[] values, float[] vectors) {
    }
}
