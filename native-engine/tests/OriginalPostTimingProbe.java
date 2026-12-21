import java.lang.reflect.*;
import sun.misc.Unsafe;

// Untouched MoveMan3 -> DriveDataPost -> ProcPlayerState chronology. Supplied
// positioning and silent HUD/sound isolate activation and reward timing.
public final class OriginalPostTimingProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        @Override public void normalize2D(ESVector out,ESVector in,int radius){out.set(radius,0,0);}
        @Override public float Atan2(ESVector a,ESVector b){return 0;}
        @Override public void SetPostEnemy(int count){}
        @Override public void SetConpaneOnlineMode(boolean enabled,int rival,int player){}
    }
    static final class Sound extends AppSndMgr {@Override public void PlaySE(int index){}}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(Manager.class));
        SceneMG scene=(SceneMG)OriginalSwapProbe.memory.allocateInstance(SceneMG.class);scene.SndMgr=(Sound)OriginalSwapProbe.memory.allocateInstance(Sound.class);OriginalSwapProbe.set(game,"smg",scene);
        SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();posts[0].isEnable=true;posts[0].type=1;
        OriginalSwapProbe.set(game,"stageObjElems",posts);OriginalSwapProbe.set(game,"pActionDataPost",posts[0]);
        OriginalSwapProbe.set(game,"playerState",80);OriginalSwapProbe.set(game,"playerStateRestFrame",12);
        Method move=GameMain.class.getDeclaredMethod("MoveMan3"),post=GameMain.class.getDeclaredMethod("DriveDataPost"),advance=GameMain.class.getDeclaredMethod("ProcPlayerState");
        move.setAccessible(true);post.setAccessible(true);advance.setAccessible(true);
        for(int frame=0;frame<45;frame++){
            OriginalSwapProbe.set(game,"gameFrame",frame);move.invoke(game);post.invoke(game);
            System.out.println("post,"+frame+","+OriginalSwapProbe.get(game,"playerState")+","+(posts[0].datapost_isAutoStepup?1:0)+","+posts[0].animFrame+","+OriginalSwapProbe.get(game,"playerHeat")+","+posts[0].UpCnt);
            advance.invoke(game);
        }
    }
}
