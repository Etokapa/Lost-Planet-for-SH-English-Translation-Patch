import java.io.*;
import java.lang.invoke.MethodHandles;
import java.lang.reflect.*;
import java.util.jar.JarFile;
import sun.misc.Unsafe;

// Untouched exit -> movement -> pose -> state -> heat/recovery -> HUD chronology.
// Supplied initial damage/HUD state; rendering submission alone is silent.
public final class OriginalSuitRecoveryProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        @Override public void SetObjPos(int index,ESVector position){}
        @Override public void SetObjAng(int index,ESVector angles){}
        @Override public void SetObjUpperAng(int index,ESVector angles){}
        @Override public void SetObjMotion(int index,int action){}
        @Override public void SetObjAnimFrame(int index,int frame){}
    }
    static int get(GameMain game,String field)throws Exception{return (Integer)OriginalSwapProbe.get(game,field);}
    static boolean flag(GameMain game,String field)throws Exception{return (Boolean)OriginalSwapProbe.get(game,field);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        byte[] original;try(JarFile jar=new JarFile(args[0]);InputStream source=jar.getInputStream(jar.getJarEntry("GameMain.class"))){original=source.readAllBytes();}
        Class<?> timer=MethodHandles.privateLookupIn(GameMain.class,MethodHandles.lookup()).defineHiddenClass(OriginalHurtCycleProbe.countdown(original),true,MethodHandles.Lookup.ClassOption.NESTMATE).lookupClass();
        Method tail=timer.getMethod("tick",GameMain.class),exit=GameMain.class.getDeclaredMethod("ChangeRideVitalState"),move=GameMain.class.getDeclaredMethod("MoveVital3"),foot=GameMain.class.getDeclaredMethod("MoveMan3"),advance=GameMain.class.getDeclaredMethod("ProcPlayerState"),heat=GameMain.class.getDeclaredMethod("UseHeat"),recover=GameMain.class.getDeclaredMethod("RecoverLife");
        for(Method method:new Method[]{exit,move,foot,advance,heat,recover})method.setAccessible(true);
        int scenario=0;
        for(int type=0;type<2;type++)for(int state:new int[]{1000,1020,1030,1040})for(int busy:new int[]{0,6,12})for(boolean exhausted:new boolean[]{false,true}){
            GameMain game=OriginalSwapProbe.game();Manager manager=(Manager)OriginalSwapProbe.memory.allocateInstance(Manager.class);manager.Smgr=(SMgr3dMember)OriginalSwapProbe.memory.allocateInstance(SMgr3dMember.class);OriginalSwapProbe.set(game,"m3d",manager);
            SVitalElem suit=new SVitalElem();suit.type=type;suit.life=state==1040?0:3900;suit.lifeMax=4000;suit.heat=exhausted?0:100000;suit.heatMax=2000000;suit.isRide=true;suit.isEnable=true;
            OriginalSwapProbe.set(game,"pRideVital",suit);OriginalSwapProbe.set(game,"isPlayerRideVital",true);OriginalSwapProbe.set(game,"playerState",state);OriginalSwapProbe.set(game,"playerStateRestFrame",state==1040?13:state==1030?17:state==1020?14:1);
            OriginalSwapProbe.set(game,"playerLife",731);OriginalSwapProbe.set(game,"playerLifeMax",1000);OriginalSwapProbe.set(game,"playerHeat",200000);OriginalSwapProbe.set(game,"playerHeatMax",2000000);OriginalSwapProbe.set(game,"isPlayerOnGround",true);OriginalSwapProbe.set(game,"GmGameMode",0);
            manager.SetConpaneLife(731,1000,busy>0?1:0);if(busy>0)manager.Smgr.cp_lifeSubCount=12-busy;
            Method pose=GameMain.class.getDeclaredMethod(type==0?"DriveDummyVitalOldOldPause3":"DriveDummyVitalNewPause3"),footPose=GameMain.class.getDeclaredMethod("DriveDummyManPause3");pose.setAccessible(true);footPose.setAccessible(true);
            for(int frame=0;frame<28;frame++){
                OriginalSwapProbe.set(game,"gameFrame",frame);CanvMain.tmpkeyon=0;exit.invoke(game);OriginalSwapProbe.set(game,"isPlayerHitThisFrame",0);
                boolean mounted=flag(game,"isPlayerRideVital");(mounted?move:foot).invoke(game);(mounted?pose:footPose).invoke(game);advance.invoke(game);heat.invoke(game);recover.invoke(game);tail.invoke(null,game);manager.ProcConpaneLife();
                System.out.println("suitRecovery,"+scenario+","+type+","+state+","+busy+","+(exhausted?1:0)+","+frame+","+(mounted?1:0)+","+get(game,"playerLife")+","+get(game,"playerHeat")+","+suit.life+","+suit.heat+","+(suit.isRide?1:0)+","+(suit.isOneGetOff?1:0)+","+(flag(game,"isReqGoToMissionFailed")?1:0)+","+(flag(game,"isSpecialIgnoreDamage")?1:0));
            }++scenario;
        }
    }
}
