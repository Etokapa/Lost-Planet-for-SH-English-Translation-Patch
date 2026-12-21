import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Calls untouched shot methods and the untouched GameProc tail in 310/320.
// Drive/Draw are no-ops in that scene; CanvMain supplies only screen constants.
// Full bullet pool isolates requests/counters, not bullet allocation or motion.
public final class OriginalSuitArmProbe {
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        boolean block;
        @Override public float Atan2(ESVector a,ESVector b){return 0;}
        @Override public void transform(ESVector out,Transform matrix,ESVector in){out.set(in);}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){p.set(a);return block;}
    }
    static String arm(SPlayerWeapon arm,boolean drawing){return ","+arm.nFramesAfterLastShot+","+(arm.isEnableMuzzleFlush==1?1:0)+(drawing?"":","+(arm.isEnableShot?1:0));}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Method set=GameMain.class.getDeclaredMethod("DBandaroVitalShotCommon",SEnemyElem.class,boolean[].class);set.setAccessible(true);
        Method old=GameMain.class.getDeclaredMethod("DVitalShotCommon",SEnemyElem.class,boolean[].class);old.setAccessible(true);
        for(int type:new int[]{22,31})for(int sequence=0;sequence<4;sequence++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            Manager manager=(Manager)memory.allocateInstance(Manager.class);OriginalEnemyShotProbe.set(game,"m3d",manager);
            OriginalEnemyShotProbe.set(game,"Ran",new OriginalEnemyShotProbe.Random());OriginalEnemyShotProbe.set(game,"sceneCode",310);
            SPlayerWeapon[] weapons=new SPlayerWeapon[3];for(int i=0;i<weapons.length;i++)weapons[i]=new SPlayerWeapon();OriginalEnemyShotProbe.set(game,"playerWeapons",weapons);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<enemies.length;i++)enemies[i]=new SEnemyElem();OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            SEnemyElem enemy=enemies[0];enemy.type=type;enemy.isEnable=true;enemy.bvital_weapons=new SPlayerWeapon[]{new SPlayerWeapon(),new SPlayerWeapon()};
            for(SPlayerWeapon weapon:enemy.bvital_weapons){weapon.type=type==22?2:1;weapon.isEnableShot=sequence!=2;}
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<bullets.length;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}OriginalEnemyShotProbe.set(game,"bulletElems",bullets);
            SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<specs.length;i++)specs[i]=new SWeaponData();OriginalEnemyShotProbe.set(game,"weaponDatas",specs);
            ESVector[] history=new ESVector[10];for(int i=0;i<history.length;i++)history[i]=new ESVector(0,0,6000);OriginalEnemyShotProbe.set(game,"player10PrevPos",history);
            for(int frame=0;frame<40;frame++){
                boolean paused=sequence==3&&frame>=8&&frame<16;
                boolean enabled=sequence!=2||frame<8||frame>=12,request=!paused&&(sequence!=1||frame%9<4);enemy.isEnable=enabled;manager.block=sequence==1&&frame>=12&&frame<18;
                // Both scenes have no Drive/Draw work. 320 also freezes the
                // gameplay frame, isolating the unconditional weapon tail.
                OriginalEnemyShotProbe.set(game,"sceneCode",paused?320:310);
                boolean[] fired={false};if(enabled&&request)(type==22?set:old).invoke(game,enemy,fired);
                String row="suitArm,"+type+","+sequence+","+frame+","+(paused?1:0)+","+(request?1:0)+","+(enabled?1:0)+","+(manager.block?1:0)+","+(fired[0]?1:0)+arm(enemy.bvital_weapons[0],true)+arm(enemy.bvital_weapons[1],true);
                game.GameProc(false);
                System.out.println(row+arm(enemy.bvital_weapons[0],false)+arm(enemy.bvital_weapons[1],false)+","+OriginalEnemyShotProbe.get(game,"gameFrame"));
            }
        }
        for(int type=0;type<4;type++)for(boolean mounted:new boolean[]{false,true}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);OriginalEnemyShotProbe.set(game,"sceneCode",320);OriginalEnemyShotProbe.set(game,"isPlayerRideVital",mounted);
            SPlayerWeapon[] weapons=new SPlayerWeapon[3];for(int i=0;i<weapons.length;i++){weapons[i]=new SPlayerWeapon();weapons[i].type=type;weapons[i].isEnableMuzzleFlush=1;}
            OriginalEnemyShotProbe.set(game,"playerWeapons",weapons);
            SVitalElem vehicle=new SVitalElem();vehicle.takeWeapons=new SPlayerWeapon[]{weapons[0],weapons[1]};OriginalEnemyShotProbe.set(game,"pRideVital",vehicle);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<enemies.length;i++)enemies[i]=new SEnemyElem();OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            for(int frame=0;frame<8;frame++){game.GameProc(false);SPlayerWeapon weapon=weapons[0];System.out.println("weaponClock,"+type+","+(mounted?1:0)+","+frame+","+weapon.nFramesAfterLastShot+","+(weapon.isEnableShot?1:0)+","+(weapon.isEnableMuzzleFlush==1?1:0)+","+OriginalEnemyShotProbe.get(game,"gameFrame"));}
        }
    }
}
