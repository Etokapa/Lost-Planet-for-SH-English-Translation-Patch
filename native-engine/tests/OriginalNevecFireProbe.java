import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Serial untouched firing request + GameProc weapon tail. Full bullet pool,
// identical history samples and supplied unobstructed queries isolate cadence.
public final class OriginalNevecFireProbe {
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        @Override public float Atan2(ESVector a,ESVector b){return 0;}
        @Override public void getAngFromDirection(ESVector out,ESVector in){out.set(0,0,0);}
        @Override public void transform(ESVector out,Transform matrix,ESVector in){out.set(in);}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionVisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Method shot=GameMain.class.getDeclaredMethod("DNevecShotCommon",SEnemyElem.class,boolean[].class,int.class);shot.setAccessible(true);
        for(int type=0;type<4;type++)for(int sequence=0;sequence<4;sequence++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field f:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(f.getModifiers())){f.setAccessible(true);if(f.getType()==ESVector.class)f.set(game,new ESVector());if(f.getType()==Transform.class)f.set(game,new Transform());}
            OriginalEnemyShotProbe.set(game,"m3d",memory.allocateInstance(Manager.class));OriginalEnemyShotProbe.Random random=new OriginalEnemyShotProbe.Random();OriginalEnemyShotProbe.set(game,"Ran",random);
            SPlayerWeapon[] weapons=new SPlayerWeapon[3];for(int i=0;i<3;i++)weapons[i]=new SPlayerWeapon();OriginalEnemyShotProbe.set(game,"playerWeapons",weapons);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            SEnemyElem enemy=enemies[0];enemy.type=15;enemy.nevec_weapon.type=type;enemy.nevec_weapon.isEnableShot=sequence!=2;enemy.nevec_isFoundNow=true;
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<20;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}OriginalEnemyShotProbe.set(game,"bulletElems",bullets);
            SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<5;i++)specs[i]=new SWeaponData();OriginalEnemyShotProbe.set(game,"weaponDatas",specs);
            ESVector[] history=new ESVector[10];for(int i=0;i<10;i++)history[i]=new ESVector(0,0,6000);OriginalEnemyShotProbe.set(game,"player10PrevPos",history);
            OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(0,0,6000));
            for(int frame=0;frame<40;frame++){
                boolean paused=sequence==3&&frame>=8&&frame<16,enabled=sequence!=2||frame<8||frame>=12,request=!paused&&(sequence!=1||frame%9<4);
                enemy.isEnable=enabled;OriginalEnemyShotProbe.set(game,"sceneCode",paused?320:310);int sourceFrame=(Integer)OriginalEnemyShotProbe.get(game,"gameFrame");
                boolean[] fired={false};if(enabled&&request)shot.invoke(game,enemy,fired,frame);game.GameProc(false);
                System.out.println("nevecFire,"+type+","+sequence+","+frame+","+(paused?1:0)+","+(enabled?1:0)+","+(request?1:0)+","+sourceFrame+","+(fired[0]?1:0)+","+random.calls+","+enemy.nevec_weapon.nFramesAfterLastShot+","+(enemy.nevec_weapon.isEnableShot?1:0));
            }
        }
    }
}
