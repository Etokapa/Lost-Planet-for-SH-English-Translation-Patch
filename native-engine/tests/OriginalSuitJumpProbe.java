import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Build-only supplied-state calls, not an original device/rendering session.
public final class OriginalSuitJumpProbe {
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        int mode,bearing;
        @Override public float Atan2(ESVector a,ESVector b){return bearing;}
        @Override public boolean GetElev(ESVector p,int ceiling){if(mode==1)return false;float y=mode==2||mode==7?75.75f:0;if(y>ceiling)return false;p.v[1]=y;return true;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(mode==8)return false;
            if(mode>=6){float y=mode==6?0:80;if(a.v[1]<=y||b.v[1]>y)return false;float t=(y-a.v[1])/(b.v[1]-a.v[1]);p.set(a.v[0]+(b.v[0]-a.v[0])*t,y,0);n.set(0,-4096,0);return true;}
            if(mode<3)return false;float t=(10-a.v[0])/(b.v[0]-a.v[0]);p.set(10,a.v[1]+(b.v[1]-a.v[1])*t,0);n.set(-4096,0,0);return true;}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(mode==8){float t=(5-a.v[0])/(b.v[0]-a.v[0]);p.set(5,a.v[1]+(b.v[1]-a.v[1])*t,0);n.set(4096,0,0);return true;}
            if(mode<4||mode>=6)return false;float x=mode==4?10.25f:5,t=(x-a.v[0])/(b.v[0]-a.v[0]);p.set(x,a.v[1]+(b.v[1]-a.v[1])*t,0);n.set(4096,0,0);return true;}
    }
    static final class JumpManager extends OriginalEnemyShotProbe.DeathManager {
        int bearing,floor,wall;
        @Override public boolean GetElev(ESVector p,int ceiling){float y=floor==2?0:75.75f;if(floor==0||ceiling<y)return false;p.v[1]=y;return true;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(wall==0||a.v[0]==b.v[0])return false;float t=(10-a.v[0])/(b.v[0]-a.v[0]);if(t<0||t>1)return false;
            p.set(10,a.v[1]+(b.v[1]-a.v[1])*t,a.v[2]+(b.v[2]-a.v[2])*t);n.set(-4096,0,0);return true;}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    static GameMain game(Unsafe memory,Mgr3d manager,int boundary,int chapter)throws Exception{
        GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
        for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
        OriginalEnemyShotProbe.mathFields(memory,manager,game);
        if(manager instanceof JumpManager){int bearing=((JumpManager)manager).bearing;double radians=bearing*Math.PI/180;
            ESVector target=new ESVector((float)(Math.sin(radians)*10000),100,(float)(Math.cos(radians)*10000));OriginalEnemyShotProbe.set(game,"playerPrevPos",target);OriginalEnemyShotProbe.set(game,"playerPos",target);}
        OriginalEnemyShotProbe.set(game,"m3d",manager);OriginalEnemyShotProbe.set(game,"WallDis",boundary==0?10000:1);OriginalEnemyShotProbe.set(game,"GmAreaNo",chapter==0?6:7);OriginalEnemyShotProbe.set(game,"playerFootDownLevel",7);
        SSnowSplashElem[] splashes=new SSnowSplashElem[20];for(int i=0;i<splashes.length;i++)splashes[i]=new SSnowSplashElem();OriginalEnemyShotProbe.set(game,"snowSplashElems",splashes);return game;
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Transform.desktopMath=true;
        Method wall=GameMain.class.getDeclaredMethod("DVanCollisionWall",SEnemyElem.class,ESVector.class);wall.setAccessible(true);
        for(int mode=0;mode<9;mode++)for(int upper:new int[]{0,-50,-100})for(int boundary=0;boundary<2;boundary++)for(int chapter=0;chapter<2;chapter++){
            Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.mode=mode;GameMain game=game(memory,manager,boundary,chapter);
            SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.pos.set(0,100,0);enemy.prevPos.set(enemy.pos);enemy.EnemyUpLevel=upper;enemy.isActNow=true;
            boolean grounded=(Boolean)wall.invoke(game,enemy,new ESVector(25,0,0));
            System.out.println("jumpWall,"+mode+","+upper+","+boundary+","+chapter+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+(enemy.isWallHit?1:0)+","+(grounded?1:0));
        }
        Method jump=GameMain.class.getDeclaredMethod("DBandaroVitalJump",SEnemyElem.class);jump.setAccessible(true);
        int[][] states={{0,0},{4,0},{5,0},{9,0},{10,0},{13,0},{14,0},{15,0},{22,0},{22,1},{22,7},{22,8},{22,15},{40,15}};
        for(int[] state:states)for(int bearing:new int[]{0,90,180,270,33,-137})for(int upper:new int[]{0,-100})for(int floor=0;floor<2;floor++)for(int wallMode=0;wallMode<2;wallMode++)for(int boundary=0;boundary<2;boundary++)for(int chapter=0;chapter<2;chapter++){
            JumpManager manager=(JumpManager)memory.allocateInstance(JumpManager.class);manager.bearing=bearing;manager.floor=floor;manager.wall=wallMode;GameMain game=game(memory,manager,boundary,chapter);
            // Isolated actor-owned prior matrix. Shared scratch corruption by
            // other actors is intentionally not emulated in the native engine.
            Transform prior=(Transform)OriginalEnemyShotProbe.get(game,"BanVitMtx");prior.rotate(0,1,0,bearing);
            int frame=state[0],landing=state[1],pose=landing>=8?24:frame>=10?23:22,poseFrame=landing>=8?6:frame>=10?0:4;
            SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.type=22;enemy.isEnable=enemy.isActNow=true;enemy.pos.set(0,100,0);enemy.prevPos.set(enemy.pos);enemy.ang.set(0,bearing,0);enemy.EnemyUpLevel=upper;enemy.nSerialFrames=frame;enemy.isElvFrame=landing;enemy.animCode=pose;enemy.EnanimFrame=poseFrame;
            jump.invoke(game,enemy);SSnowSplashElem[] effects=(SSnowSplashElem[])OriginalEnemyShotProbe.get(game,"snowSplashElems");int count=0;for(SSnowSplashElem effect:effects)if(effect.isEnable)count++;
            String row="suitJump,"+frame+","+landing+","+bearing+","+upper+","+floor+","+wallMode+","+boundary+","+chapter+","+pose+","+poseFrame+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+enemy.animCode+","+enemy.EnanimFrame+","+enemy.isElvFrame+","+(enemy.isActNow?1:0)+","+count;
            for(SSnowSplashElem effect:effects)if(effect.isEnable){if(effect.type!=5)throw new AssertionError("Unexpected jump splash type");row+=","+effect.pos.v[0]+","+effect.pos.v[1]+","+(-effect.pos.v[2]);}System.out.println(row);
        }
        int[][] sequences={{90,2,0},{0,1,-100},{270,0,-100}};
        for(int id=0;id<sequences.length;id++){
            int bearing=sequences[id][0],floor=sequences[id][1],upper=sequences[id][2];JumpManager manager=(JumpManager)memory.allocateInstance(JumpManager.class);manager.bearing=bearing;manager.floor=floor;GameMain game=game(memory,manager,0,1);
            Transform prior=(Transform)OriginalEnemyShotProbe.get(game,"BanVitMtx");prior.rotate(0,1,0,bearing);
            SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.type=22;enemy.isEnable=enemy.isActNow=true;enemy.pos.set(0,100,0);enemy.ang.set(0,bearing,0);enemy.EnemyUpLevel=upper;
            SSnowSplashElem[] effects=(SSnowSplashElem[])OriginalEnemyShotProbe.get(game,"snowSplashElems");
            for(int frame=0;frame<60&&enemy.isActNow;frame++){
                enemy.prevPos.set(enemy.pos);for(SSnowSplashElem effect:effects)effect.isEnable=false;jump.invoke(game,enemy);int count=0;for(SSnowSplashElem effect:effects)if(effect.isEnable)count++;
                String row="jumpSequence,"+id+","+frame+","+bearing+","+floor+","+upper+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+enemy.animCode+","+enemy.EnanimFrame+","+enemy.isElvFrame+","+(enemy.isActNow?1:0)+","+count;
                for(SSnowSplashElem effect:effects)if(effect.isEnable)row+=","+effect.pos.v[0]+","+effect.pos.v[1]+","+(-effect.pos.v[2]);System.out.println(row);
            }
        }
    }
}
