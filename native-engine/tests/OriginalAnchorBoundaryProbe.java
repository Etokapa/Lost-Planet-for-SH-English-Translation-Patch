import java.lang.reflect.*;
import sun.misc.Unsafe;

// Untouched DHitWallObj/Mgr3d math. Globals are supplied using the inspected
// LoadMissonData rule; this is not a full MDT loader/world execution claim.
public final class OriginalAnchorBoundaryProbe {
    record ObjectRecord(int type,int enabled,int range,float x,float z){}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method hit=GameMain.class.getDeclaredMethod("DHitWallObj",ESVector.class);hit.setAccessible(true);
        float[][] offsets={{0,0,0},{799.99f,0,0},{800,0,0},{800.01f,0,0},{565.685f,0,565.685f},{565.686f,0,565.686f},{0,4000,0},{0,-4000,0},{100000.25f,0,0},{.25f,0,.5f},{1000,0,1000},{-800,0,0},{1000000,0,0}};
        for(int layout=0;layout<7;layout++)for(int center=0;center<2;center++){
            float x=center==0?0:137.25f,z=center==0?0:-99.5f;
            ObjectRecord first=new ObjectRecord(6,1,layout==1?1:layout==2?1000:100,x,z);
            ObjectRecord last=new ObjectRecord(6,layout==1||layout==2?0:1,layout==2?1:layout==3?0:layout==4?-1:layout==6?32767:100,x,z);
            ObjectRecord[] objects=layout==0?new ObjectRecord[]{first}:layout==5?new ObjectRecord[]{first,last,new ObjectRecord(1,1,32000,x+10000,z-10000)}:new ObjectRecord[]{first,last};
            GameMain game=OriginalSwapProbe.game();String records="";
            for(ObjectRecord object:objects){
                if(!records.isEmpty())records+=",";records+="{\"type\":"+object.type+",\"enabled\":"+object.enabled+",\"range\":"+object.range+",\"position\":["+object.x+",0,"+object.z+"]}";
                if(object.type==6){OriginalSwapProbe.set(game,"WallPos",new ESVector(object.x,0,object.z));OriginalSwapProbe.set(game,"WallDis",object.range);}
            }
            for(float[] offset:offsets){ESVector point=new ESVector(x+offset[0],offset[1],z+offset[2]);
                System.out.println("{\"layout\":"+layout+",\"objects\":["+records+"],\"point\":["+point.v[0]+","+point.v[1]+","+point.v[2]+"],\"outside\":"+hit.invoke(game,point)+"}");}
        }
    }
}
