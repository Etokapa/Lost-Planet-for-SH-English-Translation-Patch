import java.lang.reflect.*;
import sun.misc.Unsafe;
import system.AppSystem;

// Build-only stationary inventory oracle. Does not construct graphics or modify the JAR.
public final class OriginalSwapProbe {
    static Unsafe memory;
    static GameMain game()throws Exception{
        GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
        for(Field field:GameMain.class.getDeclaredFields()){
            field.setAccessible(true);
            if(!Modifier.isStatic(field.getModifiers())&&field.getType()==ESVector.class)field.set(game,new ESVector());
        }
        set(game,"Vib",new AppSystem());return game;
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);
        memory=(Unsafe)access.get(null);
        Method move=GameMain.class.getDeclaredMethod("MoveMan3");move.setAccessible(true);
        Method pose=GameMain.class.getDeclaredMethod("DriveDummyManPause3");pose.setAccessible(true);
        for(int slot=0;slot<2;slot++)for(int type=0;type<4;type++)
            for(int ammo:new int[]{0,1,40,1000}){
                if(type<2?ammo==1000:ammo!=1000)continue;
                GameMain game=game();
                SPlayerWeapon[] weapons={new SPlayerWeapon(),new SPlayerWeapon(),new SPlayerWeapon()};
                weapons[slot].type=type;weapons[slot].nRestBullets=ammo;weapons[slot].isEnable=true;
                weapons[slot^1].type=type==0?1:0;weapons[slot^1].nRestBullets=30;weapons[slot^1].isEnable=true;
                set(game,"playerWeapons",weapons);set(game,"playerCurWeaponIdx",slot);set(game,"nPlayerWeapons",2);set(game,"playerState",20);
                for(int frame=0;frame<=5;frame++){
                    set(game,"playerStateContinueFrame",frame);move.invoke(game);
                    System.out.println("swap,"+slot+","+type+","+ammo+","+frame+","+get(game,"playerCurWeaponIdx")+","+(weapons[slot].isEnable?1:0)+","+get(game,"playerState"));
                    if(frame<5){pose.invoke(game);System.out.println("swapPose,"+frame+","+get(game,"playerAnimCode")+","+get(game,"playerAnimFrame"));}
                }
            }
        for(int state:new int[]{21,22,23,24})for(int slot=0;slot<2;slot++)for(int type=0;type<2;type++)
            for(int ammo:new int[]{0,type==0?599:99,type==0?600:100})for(int incoming:new int[]{1,40}){
                GameMain game=game();SPlayerWeapon[] weapons={new SPlayerWeapon(),new SPlayerWeapon(),new SPlayerWeapon()};
                weapons[slot].type=type;weapons[slot].nRestBullets=ammo;weapons[slot].nRestFillingBullets=Math.min(1,ammo);weapons[slot].isEnable=true;
                weapons[slot^1].type=type^1;weapons[slot^1].nRestBullets=10;weapons[slot^1].nRestFillingBullets=0;weapons[slot^1].isEnable=state!=22;
                SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<5;i++){specs[i]=new SWeaponData();specs[i].nMaxBullets=i==0?600:i==1?100:1000;specs[i].nMaxFillingBullets=i==0?20:i==1?1:1000;}
                SPlaceWeaponElem ground=new SPlaceWeaponElem();ground.isEnable=true;
                ground.type=state==21?2:state==23?type:(type^1);ground.nRestBullets=state==21?1000:incoming;
                set(game,"playerWeapons",weapons);set(game,"weaponDatas",specs);set(game,"placeWeapon",new SPlaceWeaponElem());set(game,"pEnablePickUpWeapon",ground);
                set(game,"isEnablePickUpWeaponValid",true);set(game,"playerCurWeaponIdx",slot);set(game,"nPlayerWeapons",state==22?1:2);set(game,"playerState",state);
                for(int frame=0;frame<=5;frame++){
                    set(game,"playerStateContinueFrame",frame);move.invoke(game);
                    if(frame<5)pose.invoke(game);
                    String line="ground,"+state+","+slot+","+type+","+ammo+","+incoming+","+frame+","+get(game,"playerCurWeaponIdx")+","+get(game,"playerState");
                    for(int i=0;i<2;i++)line+=","+(weapons[i].isEnable?1:0)+","+weapons[i].type+","+weapons[i].nRestBullets+","+weapons[i].nRestFillingBullets;
                    line+=","+(ground.isEnable?1:0)+","+ground.type+","+ground.nRestBullets+","+(frame<5?get(game,"playerAnimCode"):-1)+","+(frame<5?get(game,"playerAnimFrame"):-1);
                    System.out.println(line);
                }
            }
        for(int ammo:new int[]{0,39,40})for(int incoming:new int[]{1,40}){
            GameMain game=game();SPlayerWeapon[] weapons={new SPlayerWeapon(),new SPlayerWeapon(),new SPlayerWeapon()};
            weapons[2].type=4;weapons[2].isEnable=true;weapons[2].nRestBullets=ammo;
            SWeaponData[] specs=new SWeaponData[5];specs[4]=new SWeaponData();specs[4].nMaxBullets=40;
            SPlaceWeaponElem ground=new SPlaceWeaponElem();ground.isEnable=true;ground.type=4;ground.nRestBullets=incoming;
            set(game,"playerWeapons",weapons);set(game,"weaponDatas",specs);set(game,"pEnablePickUpWeapon",ground);set(game,"playerState",28);
            for(int frame=0;frame<=5;frame++){
                set(game,"playerStateContinueFrame",frame);move.invoke(game);if(frame<5)pose.invoke(game);
                System.out.println("grenade,"+ammo+","+incoming+","+frame+","+weapons[2].nRestBullets+","+(ground.isEnable?1:0)+","+get(game,"playerState")+","+(frame<5?get(game,"playerAnimCode"):-1)+","+(frame<5?get(game,"playerAnimFrame"):-1));
            }
        }
    }
    static void set(Object object,String name,Object value)throws Exception{Field field=GameMain.class.getDeclaredField(name);field.setAccessible(true);field.set(object,value);}
    static Object get(Object object,String name)throws Exception{Field field=GameMain.class.getDeclaredField(name);field.setAccessible(true);return field.get(object);}
}
