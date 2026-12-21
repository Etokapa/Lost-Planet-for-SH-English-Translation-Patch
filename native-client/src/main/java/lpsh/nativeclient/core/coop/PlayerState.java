package lpsh.nativeclient.core.coop;

import java.util.Arrays;

public final class PlayerState {
    private final int player;
    private int health;
    private int maximumHealth;
    private int teng;
    private int maximumTeng;
    private final int[] magazines = new int[3];
    private final int[] reserveAmmo = new int[3];
    private int grenades;
    private float x;
    private float y;
    private float z;
    private float yaw;
    private int area;
    private int mission;
    private int animation;
    private int animationFrame;
    private int currentWeapon;
    private int vehicleIndex = -1;
    private int vehicleHealth;
    private int vehicleMaximumHealth;
    private int vehicleTeng;
    private int vehicleMaximumTeng;
    private boolean incapacitated;

    public PlayerState(int player, int maximumHealth, int maximumTeng) {
        this.player = player;
        this.maximumHealth = Math.max(1, maximumHealth);
        this.maximumTeng = Math.max(0, maximumTeng);
        health = this.maximumHealth;
        teng = this.maximumTeng;
    }

    public int player() { return player; }
    public int health() { return health; }
    public int maximumHealth() { return maximumHealth; }
    public int teng() { return teng; }
    public int maximumTeng() { return maximumTeng; }
    public int[] magazines() { return magazines.clone(); }
    public int[] reserveAmmo() { return reserveAmmo.clone(); }
    public int grenades() { return grenades; }
    public float x() { return x; }
    public float y() { return y; }
    public float z() { return z; }
    public float yaw() { return yaw; }
    public int area() { return area; }
    public int mission() { return mission; }
    public int animation() { return animation; }
    public int animationFrame() { return animationFrame; }
    public int currentWeapon() { return currentWeapon; }
    public int vehicleIndex() { return vehicleIndex; }
    public int vehicleHealth() { return vehicleHealth; }
    public int vehicleMaximumHealth() { return vehicleMaximumHealth; }
    public int vehicleTeng() { return vehicleTeng; }
    public int vehicleMaximumTeng() { return vehicleMaximumTeng; }
    public boolean incapacitated() { return incapacitated; }

    public void updateVitals(int health, int maximumHealth, int teng, int maximumTeng) {
        this.maximumHealth = Math.max(1, maximumHealth);
        this.maximumTeng = Math.max(0, maximumTeng);
        this.health = Math.max(0, Math.min(health, this.maximumHealth));
        this.teng = Math.max(0, Math.min(teng, this.maximumTeng));
        if (this.health == 0) {
            incapacitated = true;
        }
    }

    public void updateResources(int[] magazines, int[] reserveAmmo, int grenades) {
        Arrays.fill(this.magazines, 0);
        Arrays.fill(this.reserveAmmo, 0);
        if (magazines != null) {
            System.arraycopy(magazines, 0, this.magazines, 0,
                    Math.min(magazines.length, this.magazines.length));
        }
        if (reserveAmmo != null) {
            System.arraycopy(reserveAmmo, 0, this.reserveAmmo, 0,
                    Math.min(reserveAmmo.length, this.reserveAmmo.length));
        }
        this.grenades = Math.max(0, grenades);
    }

    public void updateTransform(float x, float y, float z, float yaw, int area, int mission) {
        this.x = x;
        this.y = y;
        this.z = z;
        this.yaw = yaw;
        this.area = area;
        this.mission = mission;
    }

    public void updatePresentation(int animation, int animationFrame, int currentWeapon) {
        this.animation = Math.max(0, animation);
        this.animationFrame = Math.max(0, animationFrame);
        this.currentWeapon = Math.max(0, Math.min(2, currentWeapon));
    }

    public void updateVehicle(int index, int health, int maximumHealth,
                              int teng, int maximumTeng) {
        vehicleIndex = index;
        vehicleMaximumHealth = Math.max(0, maximumHealth);
        vehicleMaximumTeng = Math.max(0, maximumTeng);
        vehicleHealth = Math.max(0, Math.min(health, vehicleMaximumHealth));
        vehicleTeng = Math.max(0, Math.min(teng, vehicleMaximumTeng));
    }

    public void damage(int amount) {
        if (!incapacitated && amount > 0) {
            health = Math.max(0, health - amount);
            if (health == 0) {
                incapacitated = true;
            }
        }
    }

    public void incapacitate() {
        health = 0;
        incapacitated = true;
    }

    public void revive() {
        health = maximumHealth;
        teng = Math.min(300, maximumTeng);
        incapacitated = false;
    }

    public void missionInitialize() {
        health = maximumHealth;
        teng = maximumTeng;
        incapacitated = false;
    }

    public PlayerState copy() {
        PlayerState result = new PlayerState(player, maximumHealth, maximumTeng);
        result.updateVitals(health, maximumHealth, teng, maximumTeng);
        result.updateResources(magazines, reserveAmmo, grenades);
        result.updateTransform(x, y, z, yaw, area, mission);
        result.updatePresentation(animation, animationFrame, currentWeapon);
        result.updateVehicle(vehicleIndex, vehicleHealth, vehicleMaximumHealth,
                vehicleTeng, vehicleMaximumTeng);
        result.incapacitated = incapacitated;
        return result;
    }
}
