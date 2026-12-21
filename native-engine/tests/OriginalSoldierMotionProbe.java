import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Actual original moving-action methods and bearings. Terrain is a supplied
// flat/missing-floor component fixture; matrix coefficients come from the
// maintained desktop implementation, not an invented phone-SDK oracle.
public final class OriginalSoldierMotionProbe {
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        boolean floor;
        @Override public boolean GetElev(ESVector p,int ceiling){if(!floor)return false;p.v[1]=75;return true;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionVisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    static int frames(int action){switch(action){case 713:case 720:case 722:case 724:return 10;case 714:return 20;case 719:return 3;default:return 5;}}
    static String vector(ESVector p){return "["+p.v[0]+","+p.v[1]+","+(-p.v[2])+"]";}
    static void invoke(GameMain game,SEnemyElem enemy,int action)throws Exception{
        String name;Class<?>[] types;Object[] args;
        if(action>=725){name="DNevecLRWalk";types=new Class<?>[]{SEnemyElem.class,int.class,int.class,boolean.class,boolean.class};args=new Object[]{enemy,5,20,action==725||action==727,action>=727};}
        else if(action==720||action==721){name="DNevecBuck";types=new Class<?>[]{SEnemyElem.class,int.class};args=new Object[]{enemy,frames(action)};}
        else if(action==724){name="DNevecShotWalk";types=new Class<?>[]{SEnemyElem.class,int.class,int.class,boolean.class};args=new Object[]{enemy,10,25,true};}
        else{name="DCNevecRunSomeFrames";types=new Class<?>[]{SEnemyElem.class,int.class,boolean.class,int.class};args=new Object[]{enemy,frames(action),action==719,action==722||action==723?15:25};}
        Method method=GameMain.class.getDeclaredMethod(name,types);method.setAccessible(true);method.invoke(game,args);
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Transform.desktopMath=true;int count=0;
        for(int action:new int[]{712,713,714,719,720,721,722,723,724,725,726,727,728})for(int frame:new int[]{0,1,frames(action)-1})
            for(float yaw:new float[]{0,150,-179.75f})for(boolean moving:new boolean[]{false,true})for(boolean floor:new boolean[]{false,true})for(int variant=0;variant<4;variant++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.floor=floor;
            for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
            OriginalEnemyShotProbe.set(game,"m3d",manager);OriginalEnemyShotProbe.set(game,"WallDis",10000);OriginalEnemyShotProbe.set(game,"WallPos",new ESVector(137,100,-299));OriginalEnemyShotProbe.set(game,"playerFootDownLevel",7);
            ESVector player=variant==1?new ESVector(237,100,-199):variant==2?new ESVector(137,1100,-299):new ESVector(1137,100,1201);
            OriginalEnemyShotProbe.set(game,"playerPos",player);OriginalEnemyShotProbe.set(game,"playerPrevPos",player);OriginalEnemyShotProbe.set(game,"gameFrame",frame);
            ESVector[] history=new ESVector[10];for(int i=0;i<10;i++)history[i]=new ESVector(player.v[0],player.v[1],player.v[2]);OriginalEnemyShotProbe.set(game,"player10PrevPos",history);
            OriginalEnemyShotProbe.Random random=new OriginalEnemyShotProbe.Random();OriginalEnemyShotProbe.set(game,"Ran",random);
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<20;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}OriginalEnemyShotProbe.set(game,"bulletElems",bullets);
            SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<5;i++)specs[i]=new SWeaponData();OriginalEnemyShotProbe.set(game,"weaponDatas",specs);
            SGrenadeElem grenade=new SGrenadeElem();grenade.isEnable=variant==3;grenade.pos.set(-1063,100,-1099);OriginalEnemyShotProbe.set(game,"grenadeElems",new SGrenadeElem[]{grenade});
            SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.type=15;enemy.isEnable=enemy.isActNow=enemy.nevec_isFoundNow=true;enemy.pos.set(137,100,-299);enemy.prevPos.set(enemy.pos);enemy.ang.set(0,yaw,0);enemy.DrawAng.set(0,113,0);
            enemy.nevec_move=moving;enemy.nevec_moveContinueCount=7;enemy.nSerialFrames=frame;enemy.nevec_weapon=new SPlayerWeapon();enemy.nevec_weapon.isEnableShot=true;
            invoke(game,enemy,action);
            System.out.println("{\"action\":"+action+",\"frame\":"+frame+",\"yaw\":"+yaw+",\"moving\":"+moving+",\"floor\":"+floor+",\"variant\":"+variant+",\"player\":"+vector(player)+",\"position\":"+vector(enemy.pos)+",\"angle\":"+enemy.ang.v[1]+",\"draw\":"+enemy.DrawAng.v[1]+",\"upper\":"+enemy.EnemyUpLevel+",\"ending\":"+(!enemy.isActNow)+",\"nextMoving\":"+enemy.nevec_move+",\"pose\":"+enemy.animCode+",\"poseFrame\":"+enemy.EnanimFrame+",\"walkFrames\":"+enemy.nevec_moveContinueCount+",\"shot\":"+(!enemy.nevec_weapon.isEnableShot)+",\"shotStart\":"+vector((ESVector)OriginalEnemyShotProbe.get(game,"bulletStartPos"))+"}");++count;
        }
        Transform.desktopMath=false;System.err.println("Original moving-soldier component states: "+count);
    }
}
