import java.lang.reflect.*;
import sun.misc.Unsafe;

// Original transfer/request/state dispatch and complete GameProc weapon tail.
// Shot requests supply the inspected emission reset (ammo--, age=0, unready);
// original bullet integration/rendering and original damage delivery are excluded.
public final class OriginalSuitCadenceProbe {
    static int get(GameMain game,String field)throws Exception{return (Integer)OriginalSwapProbe.get(game,field);}
    static boolean flag(GameMain game,String field)throws Exception{return (Boolean)OriginalSwapProbe.get(game,field);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method transfer=GameMain.class.getDeclaredMethod("ChangeRideVitalState"),foot=GameMain.class.getDeclaredMethod("DriveReqForManByUser"),vital=GameMain.class.getDeclaredMethod("DriveReqForVitalByUser"),advance=GameMain.class.getDeclaredMethod("ProcPlayerState");
        for(Method method:new Method[]{transfer,foot,vital,advance})method.setAccessible(true);
        for(int type=0;type<2;type++)for(int sequence=0;sequence<5;sequence++){
            GameMain game=OriginalSwapProbe.game();Mgr3d manager=(Mgr3d)OriginalSwapProbe.memory.allocateInstance(Mgr3d.class);manager.Smgr=(SMgr3dMember)OriginalSwapProbe.memory.allocateInstance(SMgr3dMember.class);OriginalSwapProbe.set(game,"m3d",manager);
            SPlayerWeapon[] guns={new SPlayerWeapon(),new SPlayerWeapon(),new SPlayerWeapon()};for(SPlayerWeapon gun:guns){gun.type=0;gun.isEnable=gun.isEnableShot=true;gun.nRestBullets=600;gun.nRestFillingBullets=20;}OriginalSwapProbe.set(game,"playerWeapons",guns);OriginalSwapProbe.set(game,"nPlayerWeapons",1);
            SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<5;i++){specs[i]=new SWeaponData();specs[i].nMaxFillingBullets=20;}OriginalSwapProbe.set(game,"weaponDatas",specs);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();OriginalSwapProbe.set(game,"enemyElems",enemies);
            SVitalElem suit=new SVitalElem();suit.type=type;suit.life=4000;suit.heat=1000000;suit.isRide=true;suit.isEnable=true;
            for(int i=0;i<2;i++){suit.takeWeapons[i]=new SPlayerWeapon();suit.takeWeapons[i].type=1;suit.takeWeapons[i].isEnable=suit.takeWeapons[i].isEnableShot=true;suit.takeWeapons[i].nRestBullets=5;suit.takeWeapons[i].nRestFillingBullets=1;}
            OriginalSwapProbe.set(game,"pRideVital",suit);OriginalSwapProbe.set(game,"playerState",1000);OriginalSwapProbe.set(game,"playerStateRestFrame",1);OriginalSwapProbe.set(game,"isPlayerRideVital",true);OriginalSwapProbe.set(game,"playerLife",1000);OriginalSwapProbe.set(game,"playerHeat",1000000);
            OriginalSwapProbe.set(game,"isPlayerOnGround",true);OriginalSwapProbe.set(game,"ctrlMode",0);OriginalSwapProbe.set(game,"aimORman",11);OriginalSwapProbe.set(game,"normalORzoom",20);OriginalSwapProbe.set(game,"sceneCode",320);
            for(int frame=0;frame<60;frame++){
                boolean paused=sequence==3&&frame>=2&&frame<6,pickup=sequence==2&&(frame==2||frame==5||frame==6||frame==7),hit=sequence==4&&frame==2;
                int buttons=sequence==1?3:1;if(sequence==2)buttons=frame==0||frame>=7?1:frame==5?2:0;if(paused)buttons=0;
                if(hit){OriginalSwapProbe.set(game,"playerState",1020);OriginalSwapProbe.set(game,"playerStateContinueFrame",0);OriginalSwapProbe.set(game,"playerStateRestFrame",14);suit.life-=100;}
                int fired=0;
                if(!paused){
                    boolean mounted=flag(game,"isPlayerRideVital");OriginalSwapProbe.set(game,"pEnableRideVital",mounted?null:suit);OriginalSwapProbe.set(game,"isEnableRidePlaceVitalValid",!mounted);
                    CanvMain.tmpkeyon=pickup?1<<AppGB.key_config_soft_2:0;CanvMain.tmpkeys=((buttons&1)!=0?1<<AppGB.key_config_select:0)|((buttons&2)!=0?1<<AppGB.key_config_5:0);
                    transfer.invoke(game);mounted=flag(game,"isPlayerRideVital");(mounted?vital:foot).invoke(game);
                    if(mounted&&(flag(game,"isReqShot")||flag(game,"isReqThrowGrenade"))){int side=flag(game,"isReqShot")?0:1;SPlayerWeapon arm=suit.takeWeapons[side];--arm.nRestBullets;arm.nFramesAfterLastShot=0;arm.isEnableShot=false;arm.isEnableMuzzleFlush=1;fired=side+1;}
                    OriginalSwapProbe.set(game,"isReqShot",false);OriginalSwapProbe.set(game,"isReqThrowGrenade",false);advance.invoke(game);
                }
                CanvMain.tmpkeyon=CanvMain.tmpkeys=0;game.GameProc(false);
                int state=get(game,"playerState"),rest=state==1013||state==1014?get(game,"playerStateRestFrame"):0;
                System.out.println("suitCadence,"+type+","+sequence+","+frame+","+(paused?1:0)+","+(pickup?1:0)+","+buttons+","+(hit?1:0)+","+(flag(game,"isPlayerRideVital")?1:0)+","+fired+","+rest+","+(suit.takeWeapons[0].isEnableShot?1:0)+","+(suit.takeWeapons[1].isEnableShot?1:0)+","+suit.takeWeapons[0].nRestBullets+","+suit.takeWeapons[1].nRestBullets);
            }
        }
    }
}
