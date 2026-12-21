package lpsh.nativeclient.history;

public record MatchRecord(
        String id,
        String endedAtUtc,
        String mode,
        String outcome,
        int area,
        int mission,
        int durationTicks,
        int localScore,
        int remoteScore,
        int kills,
        int damageTaken,
        int rank,
        int downs,
        int revives,
        boolean friendlyFire,
        String peerName) {
}
