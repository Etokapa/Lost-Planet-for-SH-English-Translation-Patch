import java.lang.reflect.*;
import sun.misc.Unsafe;

// Build-only local human state-80/83 -> state-82 -> DriveDataPost oracle.
// Silent presentation; remote signals/poses are supplied, not original P2P.
public final class OriginalDuelPostProbe {
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method move=GameMain.class.getDeclaredMethod("MoveMan3"),drive=GameMain.class.getDeclaredMethod("DriveDataPost"),advance=GameMain.class.getDeclaredMethod("ProcPlayerState");
        move.setAccessible(true);drive.setAccessible(true);advance.setAccessible(true);
        for(int scenario=0;scenario<3;scenario++){
            boolean retake=scenario!=0;GameMain game=OriginalSwapProbe.game();
            OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(OriginalPostTimingProbe.Manager.class));
            SceneMG scene=(SceneMG)OriginalSwapProbe.memory.allocateInstance(SceneMG.class);scene.SndMgr=(OriginalPostTimingProbe.Sound)OriginalSwapProbe.memory.allocateInstance(OriginalPostTimingProbe.Sound.class);OriginalSwapProbe.set(game,"smg",scene);
            OriginalSwapProbe.set(game,"Army",1);OriginalSwapProbe.set(game,"GmGameMode",2);OriginalSwapProbe.set(game,"RivalPostPort",100);
            SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();
            SStageObjElem post=posts[0];post.isEnable=true;post.type=1;post.Army=retake?2:0;post.animFrame=retake?24:0;post.UpCnt=scenario==2?3:0;post.dataPost_switch=(short)(retake?1:0);
            OriginalSwapProbe.set(game,"stageObjElems",posts);OriginalSwapProbe.set(game,"pActionDataPost",post);
            OriginalSwapProbe.set(game,"playerState",retake?83:80);OriginalSwapProbe.set(game,"playerStateRestFrame",12);
            for(int frame=0;frame<(retake?75:45);frame++){
                move.invoke(game);drive.invoke(game);
                System.out.println("duelPost,"+scenario+","+frame+","+OriginalSwapProbe.get(game,"playerState")+","+post.animFrame+","+(post.datapost_isAutoStepup?1:0)+","+(post.datapost_isReturn?1:0)+","+post.Army+","+post.UpCnt+","+OriginalSwapProbe.get(game,"TempOnlinePoint1")+","+OriginalSwapProbe.get(game,"playerHeat"));
                advance.invoke(game);
            }
        }
        // Native authoritative-world contract: two original local MoveMan3
        // instances operate on one shared post, in fixed P1/P2 order. This is
        // NOT a simulation or acceptance claim for original peer packet order.
        Method list=GameMain.class.getDeclaredMethod("ListActionDataPost");list.setAccessible(true);
        int pair=0;
        for(int first:new int[]{0,1})for(int start:new int[]{0,12,24})for(int delay:new int[]{0,5,10,11,12,23,35}){
            SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();
            SStageObjElem post=posts[0];post.isEnable=true;post.type=1;post.animFrame=start;post.pos.set(0,0,-100);post.dataPost_switch=(short)(start==24?1:0);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++){enemies[i]=new SEnemyElem();enemies[i].isEnable=false;}
            GameMain[] players={OriginalSwapProbe.game(),OriginalSwapProbe.game()};
            for(int id=0;id<2;id++){
                GameMain game=players[id];OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(OriginalPostTimingProbe.Manager.class));
                SceneMG scene=(SceneMG)OriginalSwapProbe.memory.allocateInstance(SceneMG.class);scene.SndMgr=(OriginalPostTimingProbe.Sound)OriginalSwapProbe.memory.allocateInstance(OriginalPostTimingProbe.Sound.class);OriginalSwapProbe.set(game,"smg",scene);
                OriginalSwapProbe.set(game,"Army",id+1);OriginalSwapProbe.set(game,"GmGameMode",3);OriginalSwapProbe.set(game,"stageObjElems",posts);OriginalSwapProbe.set(game,"enemyElems",enemies);
            }
            for(int frame=0;frame<100;frame++){
                for(int id=0;id<2;id++){
                    GameMain game=players[id];
                    if(frame==(id==first?0:delay)){
                        list.invoke(game);
                        if((Boolean)OriginalSwapProbe.get(game,"isEnableActionDataPost")&&!post.datapost_isReturn&&!post.datapost_isAutoStepup){
                            OriginalSwapProbe.set(game,"playerState",post.animFrame==24?83:80);OriginalSwapProbe.set(game,"playerStateRestFrame",12);OriginalSwapProbe.set(game,"playerStateContinueFrame",0);
                        }
                    }
                    move.invoke(game);
                }
                // Execute the one global clock through the original owner view
                // so its unchanged heat-award branch credits the current owner.
                int owner=post.datapost_isReturn&&!post.datapost_isAutoStepup&&post.State==1?post.SetState:post.Army;
                drive.invoke(players[owner==2?1:0]);
                System.out.println("postPair,"+pair+","+first+","+start+","+delay+","+frame+","+post.animFrame+","+(post.datapost_isAutoStepup?1:0)+","+(post.datapost_isReturn?1:0)+","+post.State+","+post.Army+","+post.UpCnt+","+OriginalSwapProbe.get(players[0],"TempOnlinePoint1")+","+OriginalSwapProbe.get(players[1],"TempOnlinePoint1")+","+OriginalSwapProbe.get(players[0],"playerHeat")+","+OriginalSwapProbe.get(players[1],"playerHeat"));
                if(post.animFrame>=24&&post.dataPost_switch==0)post.dataPost_switch=1; // Original DrawStageObj latch.
                for(GameMain game:players)advance.invoke(game);
            }++pair;
        }
        int race=0;
        for(int start:new int[]{0,12,24})for(int signal:new int[]{0,5,10,11,12,22,35,40}){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(OriginalPostTimingProbe.Manager.class));
            SceneMG scene=(SceneMG)OriginalSwapProbe.memory.allocateInstance(SceneMG.class);scene.SndMgr=(OriginalPostTimingProbe.Sound)OriginalSwapProbe.memory.allocateInstance(OriginalPostTimingProbe.Sound.class);OriginalSwapProbe.set(game,"smg",scene);
            OriginalSwapProbe.set(game,"Army",1);OriginalSwapProbe.set(game,"GmGameMode",2);OriginalSwapProbe.set(game,"RivalPostPort",100);
            SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();SStageObjElem post=posts[0];post.isEnable=true;post.type=1;post.Army=start==24?2:0;post.animFrame=start;post.SerPortNo=0;
            OriginalSwapProbe.set(game,"stageObjElems",posts);OriginalSwapProbe.set(game,"pActionDataPost",post);OriginalSwapProbe.set(game,"playerState",start==24?83:80);OriginalSwapProbe.set(game,"playerStateRestFrame",12);
            for(int frame=0;frame<100;frame++){
                if(frame==signal)OriginalSwapProbe.set(game,"RivalPostPort",0);
                move.invoke(game);drive.invoke(game);
                System.out.println("postRace,"+race+","+start+","+signal+","+frame+","+OriginalSwapProbe.get(game,"playerState")+","+post.animFrame+","+(post.datapost_isAutoStepup?1:0)+","+(post.datapost_isReturn?1:0)+","+post.State+","+post.Army+","+post.UpCnt+","+OriginalSwapProbe.get(game,"TempOnlinePoint1")+","+OriginalSwapProbe.get(game,"playerHeat"));
                advance.invoke(game);
            }++race;
        }
    }
}
