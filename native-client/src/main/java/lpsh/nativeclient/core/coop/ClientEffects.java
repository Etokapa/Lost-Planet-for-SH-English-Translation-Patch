package lpsh.nativeclient.core.coop;

/** Reliable, one-shot consequences produced by Player 2's local simulation. */
public record ClientEffects(
        long sequence,
        int area,
        int mission,
        int eventFlagsSet,
        boolean missionSuccess,
        EnemyDamage[] enemyDamage,
        DataPostChange[] dataPostChanges) {

    public ClientEffects {
        enemyDamage = enemyDamage == null ? new EnemyDamage[0] : enemyDamage.clone();
        dataPostChanges = dataPostChanges == null
                ? new DataPostChange[0] : dataPostChanges.clone();
    }

    @Override
    public EnemyDamage[] enemyDamage() {
        return enemyDamage.clone();
    }

    @Override
    public DataPostChange[] dataPostChanges() {
        return dataPostChanges.clone();
    }

    public boolean isEmpty() {
        return eventFlagsSet == 0 && !missionSuccess
                && enemyDamage.length == 0 && dataPostChanges.length == 0;
    }

    public record EnemyDamage(int index, int type, int amount, int instance) {
        public EnemyDamage(int index, int type, int amount) { this(index, type, amount, 0); }
    }

    public record DataPostChange(int index, int army, int state, int setState,
                                 int switchValue, int animation, int animationFrame,
                                 boolean returning, boolean automatic) {
    }
}
