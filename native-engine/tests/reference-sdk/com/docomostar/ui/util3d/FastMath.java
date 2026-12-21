package com.docomostar.ui.util3d;
// Only conversions used by untouched Mgr3d.transform/TransVector_64 are supplied.
// Match the maintained OpenDoJa 12-bit conversion, not the SDK's no-op stub.
public final class FastMath {
    public static float innerIntToFloat(int value){return value/4096f;}
    public static int floatToInnerInt(float value){
        if(!Float.isFinite(value))throw new IllegalArgumentException("Non-finite oracle conversion");
        return Math.round(value*4096f);
    }
    // Same degrees contract as maintained OpenDoJa; used by the untouched
    // GameMain.Atan2 scalar helper in mantis body-angle queries.
    public static float atan(float value){
        if(!Float.isFinite(value))throw new IllegalArgumentException("Non-finite oracle atan");
        return (float)Math.toDegrees(Math.atan(value));
    }
}
