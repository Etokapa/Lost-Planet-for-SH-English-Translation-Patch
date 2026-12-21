import java.lang.reflect.*;
import java.util.concurrent.atomic.AtomicLong;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Untouched callbacks and actual seeded GRandom. Ground/wall/facing queries
// are supplied; this is not an SDK/device/pixel or arbitrary-slope oracle.
public final class OriginalSpiderProbe {
    static final class DeathSound extends AppSndMgr {int calls;@Override public void PlaySE(int index){if(index!=15)throw new AssertionError("Unexpected spider sound");calls++;}}
    static Unsafe memory;static long seedOffset;static Field wrapped;
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        int mode;boolean surfaceQuery,actualScalarGround;SChipElev surfaceGround;
        @Override public float Atan2(ESVector a,ESVector b){return 0;}
        @Override public void transform(ESVector out,Transform matrix,ESVector in){if(surfaceQuery)super.transform(out,matrix,in);else out.set(in);}
        @Override public void normalize3D(ESVector out,ESVector in,float length){
            if((int)in.v[0]==0&&(int)in.v[1]==0&&(int)in.v[2]==0)super.normalize3D(out,in,length);
            else out.set(); // Supplied damage-splash offset only; never used for compared HP/ram behavior.
        }
        @Override public boolean GetElev(ESVector p,int ceiling){if(actualScalarGround)return _getElev(surfaceGround,p,ceiling,0);if(mode==0||ceiling<75.75f)return false;p.v[1]=75.75f;return true;}
        @Override public boolean GetElev(ESVector p,ESVector angles,int ceiling){
            surfaceQuery=true;try{return _getElev2(surfaceGround==null?flatGround(mode):surfaceGround,p,angles,ceiling,0);}finally{surfaceQuery=false;}
        }
        @Override public boolean GetUpElev(ESVector p,int ceiling){p.v[1]=500;return true;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(mode!=2||a.v[2]<=-10||b.v[2]>-10)return false;float t=(-10-a.v[2])/(b.v[2]-a.v[2]);p.set(a.v[0]+(b.v[0]-a.v[0])*t,a.v[1]+(b.v[1]-a.v[1])*t,-10);n.set(0,0,4096);return true;
        }
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    static SChipElev flatGround(int mode){
        SChipElev ground=new SChipElev();ground.nElems=mode==0?0:1;ground.pElems=new SElevElem[ground.nElems];
        if(mode!=0){SElevElem floor=new SElevElem();ground.pElems[0]=floor;floor.normal.set(0,4096,0);floor.bboxMinX=floor.bboxMinZ=-20000;floor.bboxMaxX=floor.bboxMaxZ=20000;
            int[] xs={-20000,20000,0},zs={-20000,-20000,20000};for(int i=0;i<3;i++){floor.vertXs[i]=xs[i];floor.vertYs[i]=75;floor.vertZs[i]=zs[i];floor.vert[i].set(xs[i],75,zs[i]);floor.magVert[i].set(floor.vert[i]);}}
        return ground;
    }
    static SChipElev queryGround(int pattern){
        SChipElev ground=new SChipElev();ground.nElems=pattern==0?0:pattern==3||pattern==4?2:1;ground.pElems=new SElevElem[ground.nElems];
        for(int i=0;i<ground.nElems;i++){
            SElevElem floor=flatGround(1).pElems[0];int kind=pattern==3?i:pattern==4?1-i:pattern==2?1:pattern==5?2:0;
            if(kind==1){floor.normal.set(64,5760,128);for(int j=0;j<3;j++){floor.vertYs[j]=300;floor.vert[j].v[1]=floor.magVert[j].v[1]=300;}}
            if(kind==2)floor.normal.set(64,0,128);ground.pElems[i]=floor;
        }return ground;
    }
    static GameMain game(int mode,OriginalSuitOrderProbe.TraceRandom random)throws Exception{
        Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.mode=mode;
        GameMain game=OriginalSuitJumpProbe.game(memory,manager,0,0);
        for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==com.docomostar.ui.util3d.Vector3D.class){field.setAccessible(true);field.set(game,new com.docomostar.ui.util3d.Vector3D());}
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
        ESVector[] edges=new ESVector[4];for(int i=0;i<edges.length;i++)edges[i]=new ESVector();OriginalEnemyShotProbe.set(game,"edgePos",edges);
        SSplashElem[] splashes=new SSplashElem[32];for(int i=0;i<splashes.length;i++)splashes[i]=new SSplashElem();OriginalEnemyShotProbe.set(game,"splashElems",splashes);
        GRandom wrapper=new GRandom();wrapped.set(wrapper,random);OriginalEnemyShotProbe.set(game,"Ran",wrapper);
        OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(0,100,500));return game;
    }
    static SEnemyElem enemy(int frame,int range,int stop,int surface,int root){
        SEnemyElem enemy=new SEnemyElem();enemy.type=10;enemy.idx=0;enemy.isActNow=enemy.isEnable=true;enemy.nSerialFrames=frame;enemy.pos.set(0,100,0);enemy.prevPos.set(enemy.pos);
        enemy.lange=range;enemy.mySpeed=20;enemy.spider_isWalkStop=stop!=0;enemy.spider_nWalkStopFrames=7;enemy.spider_nWalkStopFrameCount=stop==2?7:0;enemy.spider_nWalkFrameCount=5;
        enemy.spider_adsorbState=surface;enemy.spider_afterAdsorbState=10;enemy.spider_targetArea.set(enemy.pos);enemy.EnanimFrame=3;
        if(root!=0)enemy.spider_GeneratorPos.set(100,100,200);return enemy;
    }
    static void sample(int action,int frame,int mode,int range,int stop,int surface,long seed,int root)throws Exception{
        OriginalSuitOrderProbe.TraceRandom random=new OriginalSuitOrderProbe.TraceRandom(seed);GameMain game=game(mode,random);SEnemyElem enemy=enemy(frame,range,stop,surface,root);
        Method method=GameMain.class.getDeclaredMethod(action==100?"DSpiderStroll":action==106?"DSpiderMove":action==101?"DSpiderAttack":"DSpiderComeOut",SEnemyElem.class);method.setAccessible(true);method.invoke(game,enemy);
        long rng=((AtomicLong)memory.getObject(random,seedOffset)).get();
        System.out.println("spiderAction,"+action+","+frame+","+mode+","+range+","+stop+","+surface+","+seed+","+root+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isActNow?1:0)+","+enemy.nSerialFrames+","+(enemy.isIgnoreBullet?1:0)+","+(enemy.spider_isWalkStop?1:0)+","+enemy.spider_nWalkStopFrameCount+","+enemy.spider_nWalkFrameCount+","+(enemy.spider_isFixTargetPos?1:0)+","+rng+","+enemy.ang.v[0]+","+enemy.ang.v[1]+","+enemy.ang.v[2]);
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);memory=(Unsafe)access.get(null);seedOffset=memory.objectFieldOffset(java.util.Random.class.getDeclaredField("seed"));wrapped=GRandom.class.getDeclaredField("Ran");wrapped.setAccessible(true);
        for(int pattern=0;pattern<6;pattern++)for(float[] point:new float[][]{{.9f,.9f},{-.9f,-.9f},{0,0},{20000.25f,0},{20000,0},{-20000,-20000}})for(int ceiling:new int[]{-500,0,75,32767}){
            GameMain game=game(0,new OriginalSuitOrderProbe.TraceRandom(2));Manager manager=(Manager)OriginalEnemyShotProbe.get(game,"m3d");manager.surfaceQuery=true;
            ESVector position=new ESVector(point[0],123,point[1]),angles=new ESVector(11,22,33);boolean found=manager._getElev2(queryGround(pattern),position,angles,ceiling,0);
            System.out.println("groundSurface,"+pattern+","+point[0]+","+point[1]+","+ceiling+","+(found?1:0)+","+position.v[1]+","+angles.v[0]+","+angles.v[1]+","+angles.v[2]);
        }
        for(int action:new int[]{100,106})for(int pattern:new int[]{2,3})for(float z:new float[]{-40.9f,40.9f}){
            GameMain game=game(0,new OriginalSuitOrderProbe.TraceRandom(2));Manager manager=(Manager)OriginalEnemyShotProbe.get(game,"m3d");manager.surfaceGround=queryGround(pattern);
            SEnemyElem enemy=enemy(0,1000,1,10,0);enemy.pos.set(30.9f,-600,z);
            Method method=GameMain.class.getDeclaredMethod(action==100?"DSpiderStroll":"DSpiderMove",SEnemyElem.class);method.setAccessible(true);method.invoke(game,enemy);
            System.out.println("spiderSurfaceAction,"+action+","+pattern+","+z+","+enemy.pos.v[1]+","+enemy.ang.v[0]+","+enemy.ang.v[1]+","+enemy.ang.v[2]);
        }
        for(int frame:new int[]{0,29})for(int mode=0;mode<2;mode++)for(int range:new int[]{0,1000})for(int stop=0;stop<3;stop++)sample(100,frame,mode,range,stop,10,2,0);
        for(int frame:new int[]{0,29})for(int mode=0;mode<3;mode++)for(int range:new int[]{100,1000})for(int stop=0;stop<3;stop++)for(int surface:new int[]{10,11})for(long seed:new long[]{2,7,0,1})sample(106,frame,mode,range,stop,surface,seed,0);
        for(int frame=0;frame<35;frame++)for(int mode=0;mode<3;mode++)sample(101,frame,mode,1000,0,10,2,0);
        for(int frame=0;frame<21;frame++)for(int root=0;root<2;root++)sample(104,frame,0,1000,0,10,2,root);
        Method death=GameMain.class.getDeclaredMethod("DSpiderDown",SEnemyElem.class);death.setAccessible(true);
        for(int frame=0;frame<30;frame++)for(int mode=0;mode<2;mode++)for(int height:new int[]{25,100})for(int surface:new int[]{10,11}){
            GameMain game=game(mode,new OriginalSuitOrderProbe.TraceRandom(2));SEnemyElem enemy=enemy(frame,1000,0,surface,0);enemy.pos.v[1]=height;
            SceneMG scene=(SceneMG)memory.allocateInstance(SceneMG.class);DeathSound sound=(DeathSound)memory.allocateInstance(DeathSound.class);scene.SndMgr=sound;OriginalEnemyShotProbe.set(game,"smg",scene);
            death.invoke(game,enemy);SSplashElem[] splashes=(SSplashElem[])OriginalEnemyShotProbe.get(game,"splashElems");int count=0,type=-1;ESVector splash=new ESVector();
            for(var element:splashes)if(element.isEnable){count++;type=element.type;splash.set(element.pos);}
            System.out.println("spiderDeath,"+frame+","+mode+","+height+","+surface+","+enemy.pos.v[1]+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isActNow?1:0)+","+(enemy.isEnable?1:0)+","+(enemy.isDead?1:0)+","+(enemy.isFreeze?1:0)+","+(enemy.isIgnoreBullet?1:0)+","+enemy.nSerialFrames+","+sound.calls+","+count+","+type+","+splash.v[0]+","+splash.v[1]+","+(-splash.v[2]));
        }
        Method driveSplash=GameMain.class.getDeclaredMethod("DriveSplash");driveSplash.setAccessible(true);
        for(int mode=0;mode<2;mode++){
            GameMain game=game(mode,new OriginalSuitOrderProbe.TraceRandom(2));SEnemyElem enemy=enemy(0,1000,0,10,0);
            SceneMG scene=(SceneMG)memory.allocateInstance(SceneMG.class);DeathSound sound=(DeathSound)memory.allocateInstance(DeathSound.class);scene.SndMgr=sound;OriginalEnemyShotProbe.set(game,"smg",scene);
            OriginalEnemyShotProbe.set(game,"SplashAnimFrames",new int[]{3,2,1,0});
            for(int frame=0;frame<33;frame++){
                if(enemy.isEnable)death.invoke(game,enemy);driveSplash.invoke(game);
                SSplashElem[] splashes=(SSplashElem[])OriginalEnemyShotProbe.get(game,"splashElems");int count=0,type=-1,sample=-1;ESVector splash=new ESVector();
                for(var element:splashes)if(element.isEnable){count++;type=element.type;sample=element.animFrame;splash.set(element.pos);}
                System.out.println("spiderDeathSequence,"+mode+","+frame+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isEnable?1:0)+","+(enemy.isFreeze?1:0)+","+enemy.nSerialFrames+","+sound.calls+","+count+","+type+","+sample+","+splash.v[0]+","+splash.v[1]+","+(-splash.v[2]));
            }
        }
        for(int root=0;root<2;root++){
            var random=new OriginalSuitOrderProbe.TraceRandom(2);GameMain game=game(0,random);SEnemyElem enemy=enemy(0,1000,0,10,root);
            Method enter=GameMain.class.getDeclaredMethod("DSpiderComeOut",SEnemyElem.class);enter.setAccessible(true);
            for(int frame=0;frame<21;frame++){enemy.prevPos.set(enemy.pos);enter.invoke(game,enemy);
                System.out.println("spiderSequence,"+root+","+frame+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnanimFrame+","+(enemy.isActNow?1:0));}
        }
        for(boolean ignored:new boolean[]{false,true}){
            GameMain game=game(0,new OriginalSuitOrderProbe.TraceRandom(2));SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();
            SEnemyElem enemy=enemy(7,1000,0,12,0);enemies[0]=enemy;enemy.actCode=105;enemy.animCode=3;enemy.EnanimFrame=4;enemy.isIgnoreBullet=ignored;enemy.prevPos.set(-999,-999,-999);OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            Method drive=GameMain.class.getDeclaredMethod("DriveEnemy");drive.setAccessible(true);drive.invoke(game);
            if(enemy.prevPos.v[1]!=100)throw new AssertionError("Original no-op dispatch was not reached");
            System.out.println("spiderNoop,"+(ignored?1:0)+","+enemy.nSerialFrames+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isIgnoreBullet?1:0));
        }
        Method generate=GameMain.class.getDeclaredMethod("DriveEnemyGenerateSpiderCommom");generate.setAccessible(true);
        for(int frame:new int[]{0,1,4,5})for(int surface:new int[]{10,11,12})for(int occupied=0;occupied<3;occupied++){
            GameMain game=game(0,new OriginalSuitOrderProbe.TraceRandom(2));SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();
            SEnemyElem gen=enemies[0];gen.type=12;gen.idx=0;gen.isEnable=true;gen.pos.set(100,100,200);gen.spiderGen_cycleBase=5;gen.spiderGen_dir=surface;gen.spiderGen_nGenSpiderIdxs=2;gen.spiderGen_genSpiderIdxs=new int[]{1,2};
            for(int i=1;i<=2;i++){enemies[i].type=10;enemies[i].idx=i;enemies[i].life=20;enemies[i].maxLife=500;enemies[i].isEnable=occupied>=i;enemies[i].spider_nWalkStopFrameCount=4;}
            OriginalEnemyShotProbe.set(game,"enemyElems",enemies);OriginalEnemyShotProbe.set(game,"nEnemyElems",3);OriginalEnemyShotProbe.set(game,"gameFrame",frame);generate.invoke(game);
            String row="spiderGenerator,"+frame+","+surface+","+occupied;for(int i=1;i<=2;i++)row+=","+(enemies[i].isEnable?1:0)+","+enemies[i].life+","+(enemies[i].isReqAct?enemies[i].reqActCode:0)+","+enemies[i].spider_nWalkStopFrameCount;System.out.println(row);
        }
        float[][] points={{0,0},{274.75f,0},{275,0},{260,99},{0,99.75f},{0,100},{0,-100},{275.1f,0}};
        for(int kind=0;kind<4;kind++)for(int point=0;point<(kind==3?1:points.length);point++)for(boolean mounted:new boolean[]{false,true})for(boolean ignored:new boolean[]{false,true}){
            GameMain game=game(0,new OriginalSuitOrderProbe.TraceRandom(2));int type=kind==1?12:10,action=kind==1?300:kind>=2?101:100,pose=kind==3?3:kind==2?2:0;
            SceneMG scene=(SceneMG)memory.allocateInstance(SceneMG.class);scene.SndMgr=(AppSndMgr)memory.allocateInstance(OriginalEnemyShotProbe.SilentSound.class);OriginalEnemyShotProbe.set(game,"smg",scene);
            OriginalEnemyShotProbe.set(game,"playerLife",1000);OriginalEnemyShotProbe.set(game,"playerDum",0);OriginalEnemyShotProbe.set(game,"gameFrame",1);OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(points[point][0],points[point][1],0));
            OriginalEnemyShotProbe.set(game,"isPlayerRideVital",mounted);SVitalElem vehicle=new SVitalElem();vehicle.life=1000;OriginalEnemyShotProbe.set(game,"pRideVital",vehicle);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();SEnemyElem enemy=enemies[0];enemy.type=type;enemy.idx=0;enemy.life=500;enemy.isEnable=true;enemy.isIgnoreBullet=ignored;enemy.actCode=action;enemy.animCode=pose;enemy.power_1=137;enemy.power_2=53;OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            game.CollisionEnemiesAndPlayer();boolean ram=enemy.isVitHit;
            ESVector[] scratch=new ESVector[5];for(int i=0;i<scratch.length;i++)scratch[i]=new ESVector();OriginalEnemyShotProbe.set(game,"ForCollisionCommonVec",scratch);
            Method damage=GameMain.class.getDeclaredMethod("DriveEnemyForCollisionCommon");damage.setAccessible(true);damage.invoke(game);
            System.out.println("smallAkridContact,"+type+","+action+","+pose+","+points[point][0]+","+points[point][1]+","+(mounted?1:0)+","+(ignored?1:0)+","+OriginalEnemyShotProbe.get(game,"playerLife")+","+vehicle.life+","+enemy.life+","+OriginalEnemyShotProbe.get(game,"playerDum")+","+(ram?1:0));
        }
    }
}
