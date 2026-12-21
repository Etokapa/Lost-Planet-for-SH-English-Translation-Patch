import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Original action callbacks, with supplied flat/missing terrain and silent
// collision-pose submission. Arbitrary-angle coefficients use pinned desktop
// math, not a claim about undocumented proprietary SDK internals.
public final class OriginalCyclopsActionProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        boolean floor;
        @Override public boolean GetElev(ESVector p,int ceiling){if(!floor||ceiling<75)return false;p.v[1]=75;return true;}
        @Override public boolean GetElev(ESVector p,float x,float y,float z,int ceiling){return GetElev(p,ceiling);}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public void SetObjPos(int index,ESVector p){}
        @Override public void SetObjAng(int index,ESVector p){}
        @Override public void SetObjUpperAng(int index,ESVector p){}
        @Override public void SetObjMotion(int index,int motion){}
        @Override public void SetObjAnimFrame(int index,int frame){}
    }
    static final class Random extends GRandom {@Override public int RunInt(int bound){if(bound!=9&&bound!=100)throw new AssertionError("Unexpected Cyclops action RNG");return 0;}}
    static int[] frames(int action){switch(action){case 1204:case 1207:return new int[]{0};case 1205:return new int[]{0,13,14,29};case 1210:return new int[]{0,3,4};case 1211:return new int[]{0,6,18,25};default:return new int[]{0,1,3};}}
    static String vector(ESVector p){return "["+p.v[0]+","+p.v[1]+","+(-p.v[2])+"]";}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);OriginalSwapProbe.memory=memory;Transform.desktopMath=true;
        int count=0;
        for(int action:new int[]{1200,1202,1203,1204,1205,1206,1207,1208,1210,1211})for(int frame:frames(action))for(float yaw:new float[]{0,150,-179.75f})for(boolean floor:new boolean[]{false,true})for(int variant=0;variant<2;variant++){
            GameMain game=OriginalSwapProbe.game();for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==Transform.class){field.setAccessible(true);field.set(game,new Transform());}
            Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.floor=floor;
            for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
            OriginalSwapProbe.set(game,"m3d",manager);OriginalSwapProbe.set(game,"Ran",new Random());OriginalSwapProbe.set(game,"frame",100);
            OriginalSwapProbe.set(game,"WallDis",100000);OriginalSwapProbe.set(game,"WallPos",new ESVector());
            ESVector target=variant==0?new ESVector(1137,100,1201):new ESVector(137,100,-1499);OriginalSwapProbe.set(game,"playerPos",target);
            ESVector[] history=new ESVector[10];for(int i=0;i<10;i++)history[i]=new ESVector(target.v[0],target.v[1],target.v[2]);OriginalSwapProbe.set(game,"player10PrevPos",history);
            SEnemyElem enemy=new SEnemyElem();enemy.type=23;enemy.idx=1;enemy.isEnable=enemy.isActNow=true;enemy.actCode=action;enemy.nSerialFrames=frame;
            enemy.pos.set(137,50,-299);enemy.prevPos.set(enemy.pos);enemy.InitPos.set(1137,50,1201);enemy.TagPos.set(target);enemy.CyWeapon=new SPlayerWeapon();enemy.CyWeapon.isEnableShot=false;
            enemy.ang.set(0,yaw,action==1211?(variant==0?40:-40):0);enemy.InitAng.set(0,0,0);enemy.UpCnt=frame==25?18:frame==18?7:3;enemy.CyTag=action==1211;
            enemy.isGardState=action==1203||action!=1202&&variant==1;
            String method=action==1200?"DCyclopsStop":action==1202?"DCyclopsOpen":action==1203?"DCyclopsClose":action==1204?"DCyclopsShot":action==1205?"DCyclopsMove1":action==1206?"DCyclopsMove2":action==1207?"DCyclopsPursuit":action==1208?"DCyclopsReturn":action==1210?"DCyclopsMove3":"DCyclopsIn";
            Method callback=action==1200?GameMain.class.getDeclaredMethod(method,SEnemyElem.class,int.class):GameMain.class.getDeclaredMethod(method,SEnemyElem.class);callback.setAccessible(true);
            if(action==1200)callback.invoke(game,enemy,10);else callback.invoke(game,enemy);
            System.out.println("{\"action\":"+action+",\"frame\":"+frame+",\"yaw\":"+yaw+",\"floor\":"+floor+",\"variant\":"+variant+",\"player\":"+vector(target)+",\"position\":"+vector(enemy.pos)+",\"angle\":"+enemy.ang.v[1]+",\"roll\":"+enemy.ang.v[2]+",\"ending\":"+(!enemy.isActNow)+",\"open\":"+enemy.isGardState+",\"up\":"+enemy.UpCnt+",\"down\":"+enemy.CyTag+"}");++count;
        }
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);int perceptions=0;
        for(boolean found:new boolean[]{false,true})for(boolean hit:new boolean[]{false,true})for(int distance:new int[]{0,1999,2000,2999,3000})for(float yaw:new float[]{0,44.99f,45,45.99f,179.75f})for(int height:new int[]{0,2001}){
            GameMain game=OriginalSwapProbe.game();Manager manager=(Manager)memory.allocateInstance(Manager.class);
            for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
            OriginalSwapProbe.set(game,"m3d",manager);OriginalSwapProbe.set(game,"Ran",new Random());OriginalSwapProbe.set(game,"Army",1);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();SEnemyElem enemy=enemies[0];enemy.isEnable=true;enemy.type=23;enemy.Army=7;enemy.isGardState=true;
            enemy.ang.set(0,yaw,0);enemy.nevec_isFoundNow=found;enemy.nevec_isReqHitFound=hit;OriginalSwapProbe.set(game,"enemyElems",enemies);
            OriginalSwapProbe.set(game,"playerPos",new ESVector(0,height,distance));order.invoke(game);
            System.out.println("{\"perception\":true,\"found\":"+found+",\"hit\":"+hit+",\"distance\":"+distance+",\"height\":"+height+",\"yaw\":"+yaw+",\"result\":"+enemy.nevec_isFoundNow+",\"remainingHit\":"+enemy.nevec_isReqHitFound+"}");++perceptions;
        }
        Transform.desktopMath=false;System.err.println("Original Cyclops action states: "+count+"; perception states: "+perceptions);
    }
}
