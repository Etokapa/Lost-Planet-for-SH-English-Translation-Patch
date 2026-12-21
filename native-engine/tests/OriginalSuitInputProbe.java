import java.lang.reflect.*;
import sun.misc.Unsafe;

// Untouched ChangeRideVitalState -> appropriate user-request dispatcher.
// Supplied stationary input/inventory; no shot integration or rendering.
public final class OriginalSuitInputProbe {
    static int get(GameMain game,String field)throws Exception{return (Integer)OriginalSwapProbe.get(game,field);}
    static boolean flag(GameMain game,String field)throws Exception{return (Boolean)OriginalSwapProbe.get(game,field);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method transfer=GameMain.class.getDeclaredMethod("ChangeRideVitalState"),foot=GameMain.class.getDeclaredMethod("DriveReqForManByUser"),vital=GameMain.class.getDeclaredMethod("DriveReqForVitalByUser");
        for(Method method:new Method[]{transfer,foot,vital})method.setAccessible(true);
        for(int state:new int[]{0,13,20,50,70,30,80,82,1000,1013,1014,1020,1030})for(int busy:new int[]{0,6})for(int weapons:new int[]{1,2})for(boolean ground:new boolean[]{false,true})for(int buttons=0;buttons<4;buttons++){
            GameMain game=OriginalSwapProbe.game();Mgr3d manager=(Mgr3d)OriginalSwapProbe.memory.allocateInstance(Mgr3d.class);manager.Smgr=(SMgr3dMember)OriginalSwapProbe.memory.allocateInstance(SMgr3dMember.class);manager.Smgr.cp_isEnableLifeSubCount=busy>0;OriginalSwapProbe.set(game,"m3d",manager);
            SWeaponData[] specs=new SWeaponData[6];for(int i=0;i<specs.length;i++){specs[i]=new SWeaponData();specs[i].nMaxFillingBullets=20;}
            SPlayerWeapon[] guns={new SPlayerWeapon(),new SPlayerWeapon(),new SPlayerWeapon()};for(int i=0;i<guns.length;i++){guns[i].type=i==2?4:i;guns[i].isEnable=true;guns[i].isEnableShot=true;guns[i].nRestBullets=100;guns[i].nRestFillingBullets=20;}
            OriginalSwapProbe.set(game,"playerWeapons",guns);OriginalSwapProbe.set(game,"weaponDatas",specs);OriginalSwapProbe.set(game,"nPlayerWeapons",weapons);OriginalSwapProbe.set(game,"playerCurWeaponIdx",0);
            SPlaceWeaponElem pickup=new SPlaceWeaponElem();pickup.type=2;pickup.nRestBullets=100;pickup.isEnable=true;OriginalSwapProbe.set(game,"pEnablePickUpWeapon",pickup);OriginalSwapProbe.set(game,"isEnablePickUpWeaponValid",ground);
            SVitalElem suit=new SVitalElem();suit.life=4000;suit.heat=100000;suit.isRide=state>=1000;suit.isEnable=true;for(int i=0;i<2;i++){suit.takeWeapons[i]=new SPlayerWeapon();suit.takeWeapons[i].type=1;suit.takeWeapons[i].isEnable=true;suit.takeWeapons[i].isEnableShot=true;suit.takeWeapons[i].nRestBullets=5;suit.takeWeapons[i].nRestFillingBullets=5;}
            OriginalSwapProbe.set(game,"playerState",state);OriginalSwapProbe.set(game,"playerStateRestFrame",state==0||state==1000?0:12);OriginalSwapProbe.set(game,"playerLife",1000);OriginalSwapProbe.set(game,"playerHeat",200000);
            OriginalSwapProbe.set(game,"isPlayerRideVital",state>=1000);OriginalSwapProbe.set(game,"pRideVital",state>=1000?suit:null);OriginalSwapProbe.set(game,"pEnableRideVital",state<1000?suit:null);OriginalSwapProbe.set(game,"isEnableRidePlaceVitalValid",state<1000);
            OriginalSwapProbe.set(game,"isPlayerOnGround",true);OriginalSwapProbe.set(game,"AncFlag",state==70);OriginalSwapProbe.set(game,"ctrlMode",0);OriginalSwapProbe.set(game,"aimORman",11);OriginalSwapProbe.set(game,"normalORzoom",20);
            CanvMain.tmpkeyon=1<<AppGB.key_config_soft_2;CanvMain.tmpkeys=((buttons&1)!=0?1<<AppGB.key_config_select:0)|((buttons&2)!=0?1<<AppGB.key_config_5:0);
            transfer.invoke(game);boolean mounted=flag(game,"isPlayerRideVital");(mounted?vital:foot).invoke(game);
            System.out.println("suitInput,"+state+","+busy+","+weapons+","+(ground?1:0)+","+buttons+","+(mounted?1:0)+","+get(game,"playerState")+","+(flag(game,"isReqShot")?1:0)+","+(flag(game,"isReqThrowGrenade")?1:0));
        }
        CanvMain.tmpkeyon=CanvMain.tmpkeys=0;
    }
}
