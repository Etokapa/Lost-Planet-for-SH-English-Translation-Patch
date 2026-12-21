import java.lang.reflect.*;
import sun.misc.Unsafe;

// Calls untouched human pose selection. Supplied state, not a full player loop.
public final class OriginalPlayerPoseProbe {
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method pose=GameMain.class.getDeclaredMethod("DriveDummyManPause3");pose.setAccessible(true);
        for(float yaw:new float[]{-179.75f,-131,-130.99f,-65,64.99f,65,130.99f,131,179.75f})for(float prior:new float[]{-170.75f,0,120.75f})
          for(boolean moving:new boolean[]{false,true})for(boolean firing:new boolean[]{false,true})for(boolean back:new boolean[]{false,true})for(boolean ground:new boolean[]{false,true})for(int frame:new int[]{0,15,24}){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"playerState",0);
            ((ESVector)OriginalSwapProbe.get(game,"playerAng")).set(0,0,0);((ESVector)OriginalSwapProbe.get(game,"aimAng")).set(25.75f,yaw,0);
            ((ESVector)OriginalSwapProbe.get(game,"playerRelativeBodyAng")).set(12.75f,prior,0);
            OriginalSwapProbe.set(game,"playerIsMove",moving);OriginalSwapProbe.set(game,"isPushShot",firing);OriginalSwapProbe.set(game,"isPlayerMoveBack",back);
            OriginalSwapProbe.set(game,"isPlayerOnGround",ground);OriginalSwapProbe.set(game,"playerMoveFrames",frame);pose.invoke(game);
            ESVector angles=(ESVector)OriginalSwapProbe.get(game,"playerRelativeBodyAng"),upper=(ESVector)OriginalSwapProbe.get(game,"playerAnimUpperAng");
            System.out.println("playerPose,"+yaw+","+prior+","+(moving?1:0)+","+(firing?1:0)+","+(back?1:0)+","+(ground?1:0)+","+frame+","+OriginalSwapProbe.get(game,"playerAnimCode")+","+OriginalSwapProbe.get(game,"playerAnimFrame")+","+angles.v[0]+","+angles.v[1]+","+upper.v[0]+","+upper.v[1]+","+OriginalSwapProbe.get(game,"playerRelativeBodyAngStep"));
        }
    }
}
