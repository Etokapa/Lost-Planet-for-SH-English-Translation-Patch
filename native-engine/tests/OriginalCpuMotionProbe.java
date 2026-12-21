import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Untouched CPU collision/moving callbacks. Supplied floor/axis-wall queries,
// silent collision-pose submission and pinned desktop matrix math are adapters.
public final class OriginalCpuMotionProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        boolean floor;int walls;
        @Override public boolean GetElev(ESVector p,int ceiling){if(!floor||ceiling<75)return false;p.v[1]=75;return true;}
        boolean plane(ESVector a,ESVector b,ESVector p,ESVector n,float x){if(a.v[0]==b.v[0])return false;float t=(x-a.v[0])/(b.v[0]-a.v[0]);if(t<0||t>1)return false;p.set(x,a.v[1]+(b.v[1]-a.v[1])*t,a.v[2]+(b.v[2]-a.v[2])*t);n.set(-4096,0,0);return true;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return walls>=1&&walls<=3&&plane(a,b,p,n,walls==3?5:10);}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return (walls==2||walls==3)&&plane(a,b,p,n,walls==3?10:5);}
        @Override public void SetObjPos(int index,ESVector p){}
        @Override public void SetObjAng(int index,ESVector p){}
        @Override public void SetObjUpperAng(int index,ESVector p){}
        @Override public void SetObjMotion(int index,int motion){}
        @Override public void SetObjAnimFrame(int index,int frame){}
    }
    static Unsafe memory;
    static GameMain game(boolean floor,int walls,boolean boundary)throws Exception{
        GameMain game=OriginalSwapProbe.game();for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==Transform.class){field.setAccessible(true);field.set(game,new Transform());}
        Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.floor=floor;manager.walls=walls;
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
        OriginalSwapProbe.set(game,"m3d",manager);OriginalSwapProbe.set(game,"playerFootDownLevel",7);OriginalSwapProbe.set(game,"WallDis",boundary?1:100000);OriginalSwapProbe.set(game,"WallPos",new ESVector());OriginalSwapProbe.set(game,"animInfo",new int[2]);return game;
    }
    static String vector(ESVector p){return "["+p.v[0]+","+p.v[1]+","+(-p.v[2])+"]";}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);memory=(Unsafe)access.get(null);OriginalSwapProbe.memory=memory;Transform.desktopMath=true;
        Method collision=GameMain.class.getDeclaredMethod("DCpuCollisionWall",SEnemyElem.class,ESVector.class);collision.setAccessible(true);int count=0;
        for(int upper:new int[]{-100,0,100})for(int rival:new int[]{-100,0,100})for(boolean floor:new boolean[]{false,true})for(int walls=0;walls<5;walls++)for(boolean boundary:new boolean[]{false,true})for(int prior=0;prior<2;prior++){
            GameMain game=game(floor,walls,boundary);SEnemyElem enemy=new SEnemyElem();enemy.type=30;enemy.idx=1;enemy.isActNow=true;enemy.pos.set(0,100,0);enemy.prevPos.set(prior==0?0:-5,prior==0?100:120,0);enemy.EnemyUpLevel=upper;enemy.Rival.RivalUplevel=rival;enemy.Rival.isPlayerOnGround=prior!=0;
            collision.invoke(game,enemy,new ESVector(30,0,0));
            System.out.println("{\"collision\":true,\"upper\":"+upper+",\"rival\":"+rival+",\"floor\":"+floor+",\"walls\":"+walls+",\"boundary\":"+boundary+",\"prior\":"+prior+",\"position\":"+vector(enemy.pos)+",\"afterUpper\":"+enemy.EnemyUpLevel+",\"afterRival\":"+enemy.Rival.RivalUplevel+",\"grounded\":"+enemy.Rival.isPlayerOnGround+",\"wallHit\":"+enemy.isWallHit+"}");++count;
        }
        int moves=0;
        for(int action:new int[]{1001,1008,1009,1012,1011})for(int frame:new int[]{0,1,action==1001?19:action==1012?4:9})for(float yaw:new float[]{0,150,-179.75f})for(boolean floor:new boolean[]{false,true})for(int variant=0;variant<2;variant++){
            GameMain game=game(floor,0,false);SEnemyElem enemy=new SEnemyElem();enemy.type=30;enemy.idx=1;enemy.isEnable=enemy.isActNow=true;enemy.actCode=action;enemy.nSerialFrames=frame;enemy.pos.set(137,100,-299);enemy.prevPos.set(enemy.pos);enemy.ang.set(0,yaw,0);enemy.Rival.Army=2;enemy.Rival.isPlayerOnGround=true;
            ESVector far=new ESVector(1137,100,1201),near=new ESVector(137,100,-199);ESVector player=variant==0?far:near;
            enemy.Rival.TagPos.set(variant==1&&(action==1001||action==1012)?far:player);OriginalSwapProbe.set(game,"playerPos",player);
            SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();posts[0].isEnable=true;posts[0].type=1;posts[0].Army=1;posts[0].pos.set(enemy.Rival.TagPos);OriginalSwapProbe.set(game,"stageObjElems",posts);enemy.Rival.Post=0;
            ESVector tag=new ESVector();tag.set(enemy.Rival.TagPos);
            Method move;if(action==1011){move=GameMain.class.getDeclaredMethod("DcpuRivalPostMove",SEnemyElem.class);move.setAccessible(true);move.invoke(game,enemy);}
            else{boolean side=action==1008||action==1009;move=GameMain.class.getDeclaredMethod(side?"DCpuRivalHoMove":"DCpuRivalMove",SEnemyElem.class,int.class,boolean.class,int.class);move.setAccessible(true);move.invoke(game,enemy,side?10:action==1001?20:5,side?action==1008:action==1012,action==1001?30:20);}
            System.out.println("{\"action\":"+action+",\"frame\":"+frame+",\"yaw\":"+yaw+",\"floor\":"+floor+",\"variant\":"+variant+",\"player\":"+vector(player)+",\"tag\":"+vector(tag)+",\"position\":"+vector(enemy.pos)+",\"angle\":"+enemy.ang.v[1]+",\"upper\":"+enemy.EnemyUpLevel+",\"rival\":"+enemy.Rival.RivalUplevel+",\"grounded\":"+enemy.Rival.isPlayerOnGround+",\"ending\":"+(!enemy.isActNow)+",\"points\":"+enemy.Rival.NowPlayerPoint+",\"pose\":"+enemy.animCode+",\"poseFrame\":"+enemy.EnanimFrame+",\"relativePitch\":"+enemy.Rival.RivalRelativeBodyAng.v[0]+",\"relativeYaw\":"+enemy.Rival.RivalRelativeBodyAng.v[1]+",\"walkFrames\":"+enemy.nevec_moveContinueCount+"}");++moves;
        }
        Transform.desktopMath=false;System.err.println("Original CPU collision states: "+count+"; moving states: "+moves);
    }
}
