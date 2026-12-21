import java.lang.reflect.*;
import sun.misc.Unsafe;

// Untouched relative-pose selector and SetRivalAnim object orientation.
// Only collision/render-object submission is replaced by a recorder.
public final class OriginalCpuPoseProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}float yaw;
        @Override public void SetObjAng(int index,ESVector value){yaw=value.v[1];}
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method pose=GameMain.class.getDeclaredMethod("_RivalMoveAnimComon",SEnemyElem.class,RivalPlayer.class,int.class),upper=GameMain.class.getDeclaredMethod("SetRivalAnim",int.class,int.class,float.class);pose.setAccessible(true);upper.setAccessible(true);
        int count=0;
        for(float angle:new float[]{-179.75f,-131,-130.99f,-65,64.99f,65,130.99f,131,179.75f})for(float prior:new float[]{-170.75f,0,120.75f})for(boolean moving:new boolean[]{false,true})for(boolean firing:new boolean[]{false,true})for(boolean backwards:new boolean[]{false,true})for(int frame:new int[]{0,15,16,23,24}){
            GameMain game=OriginalSwapProbe.game();Manager manager=(Manager)OriginalSwapProbe.memory.allocateInstance(Manager.class);OriginalSwapProbe.set(game,"m3d",manager);
            SEnemyElem enemy=new SEnemyElem();RivalPlayer rival=enemy.Rival;rival.RivalAng.set(25.75f,angle,0);rival.TagAng.set();rival.RivalRelativeBodyAng.set(12.75f,prior,0);rival.RivalIsMove=moving;rival.isPushShot=firing;rival.isPlayerMoveBack=backwards;
            pose.invoke(game,enemy,rival,frame);upper.invoke(game,0,enemy.animCode,137.25f);
            System.out.println("cpuPose,"+angle+","+prior+","+(moving?1:0)+","+(firing?1:0)+","+(backwards?1:0)+","+frame+","+enemy.animCode+","+enemy.EnanimFrame+","+rival.RivalRelativeBodyAng.v[0]+","+rival.RivalRelativeBodyAng.v[1]+","+rival.RivalAnimUpperAng.v[0]+","+rival.RivalAnimUpperAng.v[1]+","+rival.RivalRelativeBodyAngStep+","+manager.yaw);++count;
        }
        for(int action=0;action<45;action++)for(float yaw:new float[]{-179.75f,0,137.25f}){
            GameMain game=OriginalSwapProbe.game();Manager manager=(Manager)OriginalSwapProbe.memory.allocateInstance(Manager.class);OriginalSwapProbe.set(game,"m3d",manager);upper.invoke(game,0,action,yaw);
            System.out.println("cpuUpper,"+action+","+yaw+","+manager.yaw);
        }
        System.err.println("Original CPU relative poses: "+count+"; upper orientations: 135");
    }
}
