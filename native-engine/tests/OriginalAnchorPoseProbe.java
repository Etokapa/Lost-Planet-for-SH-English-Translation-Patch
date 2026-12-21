import java.lang.reflect.*;
import sun.misc.Unsafe;

// Untouched state-70 directional pose selection, with supplied angle history.
// No movement/physics/rendering or preceding normal-state pose is simulated.
public final class OriginalAnchorPoseProbe {
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method pose=GameMain.class.getDeclaredMethod("DriveDummyManPause3");pose.setAccessible(true);
        for(float relative:new float[]{-179.75f,-131,-130.99f,-65,64.99f,65,130.99f,131,179.75f})for(float bodyYaw:new float[]{0,137.25f})for(float bodyPitch:new float[]{-15.75f,0})for(float aimPitch:new float[]{-36,11})
            for(float priorPitch:new float[]{-17.75f,0})for(float priorYaw:new float[]{-170.75f,0,120.75f})for(int frame:new int[]{0,11,12}){
                float aimYaw=bodyYaw+relative;while(aimYaw>=180)aimYaw-=360;while(aimYaw< -180)aimYaw+=360;
                GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"playerState",70);OriginalSwapProbe.set(game,"playerStateContinueFrame",frame);
                ((ESVector)OriginalSwapProbe.get(game,"playerAng")).set(bodyPitch,bodyYaw,0);((ESVector)OriginalSwapProbe.get(game,"aimAng")).set(aimPitch,aimYaw,0);((ESVector)OriginalSwapProbe.get(game,"playerRelativeBodyAng")).set(priorPitch,priorYaw,0);
                pose.invoke(game);ESVector angles=(ESVector)OriginalSwapProbe.get(game,"playerRelativeBodyAng"),upper=(ESVector)OriginalSwapProbe.get(game,"playerAnimUpperAng");
                System.out.println("anchorPose,"+bodyPitch+","+bodyYaw+","+aimPitch+","+aimYaw+","+priorPitch+","+priorYaw+","+frame+","+OriginalSwapProbe.get(game,"playerAnimCode")+","+OriginalSwapProbe.get(game,"playerAnimFrame")+","+angles.v[0]+","+angles.v[1]+","+upper.v[0]+","+upper.v[1]+","+OriginalSwapProbe.get(game,"playerRelativeBodyAngStep"));
            }
    }
}
