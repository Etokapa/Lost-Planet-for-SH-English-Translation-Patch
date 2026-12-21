import java.lang.reflect.*;
import sun.misc.Unsafe;
// Untouched DriveDataPost, after a supplied CPU reach signal. No rendering,
// movement, mission edits or native CPU-policy decisions are supplied as proof.
public final class OriginalPostReturnProbe {
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method drive=GameMain.class.getDeclaredMethod("DriveDataPost");drive.setAccessible(true);
        for(int start:new int[]{0,1,12,24}){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(OriginalPostTimingProbe.Manager.class));
            OriginalSwapProbe.set(game,"GmGameMode",2);OriginalSwapProbe.set(game,"Army",1);OriginalSwapProbe.set(game,"RivalPostPort",0);OriginalSwapProbe.set(game,"OnlinePoint1",300);
            SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();
            SStageObjElem post=posts[0];post.isEnable=true;post.type=1;post.Army=1;post.animFrame=start;post.SerPortNo=0;
            OriginalSwapProbe.set(game,"stageObjElems",posts);
            for(int frame=0;frame<51;frame++){
                drive.invoke(game);
                System.out.println("postReturn,"+start+","+frame+","+post.animFrame+","+(post.datapost_isReturn?1:0)+","+post.Army+","+post.UpCnt+","+OriginalSwapProbe.get(game,"OnlinePoint1")+","+OriginalSwapProbe.get(game,"playerHeat"));
            }
        }
    }
}
