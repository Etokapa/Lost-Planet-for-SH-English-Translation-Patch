package com.docomostar.ui.util3d;
// Oracle-only replacement for the SDK's no-op vector stub. GetCollision builds
// axis-aligned box faces by default. Refuse non-axis normals unless a probe
// explicitly opts into the pinned desktop compatibility implementation.
public final class Vector3D {
    // Explicit opt-in for authored, non-axis terrain. Delegate normalization
    // to pinned desktop SDK compatibility math, never claim device-SDK parity.
    public static boolean desktopMath;
    private float x,y,z;
    public Vector3D(){}
    public void set(float x,float y,float z){this.x=x;this.y=y;this.z=z;}
    public float getX(){return x;}public float getY(){return y;}public float getZ(){return z;}
    public void normalize(){
        if(desktopMath){try{
            Class<?> type=Class.forName("com.nttdocomo.ui.util3d.Vector3D");Object vector=type.getConstructor().newInstance();
            type.getMethod("set",float.class,float.class,float.class).invoke(vector,x,y,z);type.getMethod("normalize").invoke(vector);
            set(((Number)type.getMethod("getX").invoke(vector)).floatValue(),((Number)type.getMethod("getY").invoke(vector)).floatValue(),((Number)type.getMethod("getZ").invoke(vector)).floatValue());return;
        }catch(Exception e){throw new IllegalStateException("Pinned desktop vector normalization failed",e);}}
        if((x!=0?1:0)+(y!=0?1:0)+(z!=0?1:0)!=1)throw new IllegalStateException("Box oracle requires an axis normal");
        set(Math.signum(x),Math.signum(y),Math.signum(z));
    }
}
