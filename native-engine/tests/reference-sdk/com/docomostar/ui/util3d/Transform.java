package com.docomostar.ui.util3d;
// Build-only axis X-then-Y quarter-turn and one Y-64 ground-query adapter.
// The latter follows maintained OpenDoJa's fixed-point coefficient contract;
// it is not an oracle for arbitrary proprietary SDK matrices.
public final class Transform {
    // Opt-in only for the worm probe. Delegate to the pinned, maintained
    // OpenDoJa math implementation rather than inventing an arbitrary-angle
    // SDK oracle here. Other original-code probes retain their strict adapter.
    public static boolean desktopMath;
    private Object desktop;
    private static final class Desktop {
        static final Class<?> TYPE=type();
        static final java.lang.reflect.Method RESET=method("setIdentity"),ROTATE=method("rotate",float.class,float.class,float.class,float.class),GET=method("get",int.class),TRANSLATE=method("translate",float.class,float.class,float.class);
        static final Class<?> VECTOR=vectorType();
        static final java.lang.reflect.Method TRANSFORM=method("transVector",VECTOR,VECTOR);
        static Class<?> vectorType(){try{return Class.forName("com.nttdocomo.ui.util3d.Vector3D");}catch(Exception e){throw new ExceptionInInitializerError(e);}}
        static Class<?> type(){try{return Class.forName("com.nttdocomo.ui.util3d.Transform");}catch(Exception e){throw new ExceptionInInitializerError(e);}}
        static java.lang.reflect.Method method(String name,Class<?>... parameters){try{return TYPE.getMethod(name,parameters);}catch(Exception e){throw new ExceptionInInitializerError(e);}}
    }
    private Object desktopCall(java.lang.reflect.Method method,Object... values){try{if(desktop==null)desktop=Desktop.TYPE.getConstructor().newInstance();return method.invoke(desktop,values);}catch(Exception e){throw new IllegalStateException("Maintained desktop math adapter failed",e);}}
    public static String desktopMathOrigin(){return Desktop.TYPE.getProtectionDomain().getCodeSource().getLocation().toString();}
    private int quarter,pitchQuarter;private boolean surface64;private float tx,ty,tz;
    public Transform(){setIdentity();}
    public void setIdentity(){if(desktopMath){desktopCall(Desktop.RESET);return;}quarter=pitchQuarter=0;surface64=false;tx=ty=tz=0;}
    public void rotate(float x,float y,float z,float degrees){
        if(desktopMath){desktopCall(Desktop.ROTATE,x,y,z,degrees);return;}
        if(degrees==0)return;
        if(x==1&&y==0&&z==0&&degrees%90==0&&quarter==0&&!surface64){pitchQuarter=Math.floorMod(pitchQuarter+(int)(degrees/90),4);return;}
        if(x==0&&y==1&&z==0&&degrees==64&&!surface64&&quarter==0&&pitchQuarter==0){surface64=true;return;}
        if(surface64)throw new IllegalArgumentException("Ground oracle supports a single Y-64 rotation only");
        if(x!=0||y!=1||z!=0||degrees%90!=0)throw new IllegalArgumentException("Oracle supports Y quarter-turns only");
        quarter=Math.floorMod(quarter+(int)(degrees/90),4);
    }
    public float get(int index){
        if(desktopMath)return ((Number)desktopCall(Desktop.GET,index)).floatValue();
        if(index<0||index>11)throw new IllegalArgumentException("Oracle exposes a 3x4 matrix only");
        float c=new int[]{1,0,-1,0}[quarter],s=new int[]{0,1,0,-1}[quarter];
        if(pitchQuarter!=0){int cp=new int[]{1,0,-1,0}[pitchQuarter],sp=new int[]{0,1,0,-1}[pitchQuarter];
            switch(index){case 0:return c;case 2:return s;case 4:return sp*s;case 5:return cp;case 6:return -sp*c;case 8:return -cp*s;case 9:return sp;case 10:return cp*c;case 3:return tx;case 7:return ty;case 11:return tz;default:return 0;}}
        if(surface64){int phase=Math.round(64*(2048f/180f));c=Math.round(Math.sin((phase+1024)*Math.PI/2048)*4096)/4096f;s=Math.round(Math.sin(phase*Math.PI/2048)*4096)/4096f;}
        switch(index){case 0:case 10:return c;case 2:return s;case 8:return -s;case 5:return 1;case 3:return tx;case 7:return ty;case 11:return tz;default:return 0;}
    }
    public void translate(float x,float y,float z){
        if(desktopMath){desktopCall(Desktop.TRANSLATE,x,y,z);return;}
        if(quarter!=0||pitchQuarter!=0||surface64)throw new IllegalArgumentException("Oracle requires translation before rotation");
        tx+=x;ty+=y;tz+=z;
    }
    public void transVector(Vector3D input,Vector3D output){
        if(desktopMath){try{
            Object source=Desktop.VECTOR.getConstructor(float.class,float.class,float.class).newInstance(input.getX(),input.getY(),input.getZ());
            Object target=Desktop.VECTOR.getConstructor().newInstance();desktopCall(Desktop.TRANSFORM,source,target);
            output.set(((Number)Desktop.VECTOR.getMethod("getX").invoke(target)).floatValue(),((Number)Desktop.VECTOR.getMethod("getY").invoke(target)).floatValue(),((Number)Desktop.VECTOR.getMethod("getZ").invoke(target)).floatValue());return;
        }catch(Exception e){throw new IllegalStateException("Maintained desktop vector adapter failed",e);}}
        if(surface64||pitchQuarter!=0)throw new IllegalArgumentException("Ground/pitched oracle uses matrix coefficients only");
        if(input.getX()==0&&input.getY()==200/4096f&&input.getZ()==200/4096f){
            // DSpiderDown's one authored splash offset, not general SDK math.
            float value=200/4096f;int c=new int[]{1,0,-1,0}[quarter],s=new int[]{0,1,0,-1}[quarter];
            output.set(s*value+tx,value+ty,c*value+tz);return;
        }
        // BombCollisionCommon reads zero root point 0 for every original spider
        // pose; all other archetypes map to -1 (zero) in EneTypeToObjType.
        // Do not silently stand in for general fixed-point transVector math.
        if(input.getX()!=0||input.getY()!=0||input.getZ()!=0)throw new IllegalArgumentException("Blast oracle requires a zero authored root");
        output.set(tx,ty,tz);
    }
}
