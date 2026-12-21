import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Untouched actions and Mgr3d bearings, using maintained desktop matrix math.
// Scalar terrain/planar intersections and unused normalization are adapters;
// this is not proprietary SDK/device or complete camera numeric parity.
public final class OriginalWormProbe {
    static final class Sound extends AppSndMgr {int count,last=-1;@Override public void PlaySE(int index){++count;last=index;}}
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        int ground;
        @Override public void normalize3D(ESVector out,ESVector in,float length){out.set();}
        @Override public boolean GetElev(ESVector p,int ceiling){if(ground!=1)return false;p.v[1]=75;return true;}
        boolean wall(ESVector a,ESVector b,ESVector p,ESVector n,float z){
            if(a.v[2]<=z||b.v[2]>z)return false;float t=(z-a.v[2])/(b.v[2]-a.v[2]);p.set(a.v[0]+(b.v[0]-a.v[0])*t,a.v[1]+(b.v[1]-a.v[1])*t,z);n.set(0,0,4096);return true;
        }
        @Override public boolean CollisionVisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return (ground==2||ground==4)&&wall(a,b,p,n,-10);}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return (ground==3||ground==4)&&wall(a,b,p,n,-5);}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(ground!=1||a.v[1]<=75||b.v[1]>75)return false;float t=(75-a.v[1])/(b.v[1]-a.v[1]);p.set(a.v[0]+(b.v[0]-a.v[0])*t,75,a.v[2]+(b.v[2]-a.v[2])*t);n.set(0,4096,0);return true;}
    }
    static void run(Unsafe memory)throws Exception{
        Transform.desktopMath=true;
        try{samples(memory);sequences(memory);contacts(memory);damages(memory);lifecycle(memory);triggerSignals(memory);}finally{Transform.desktopMath=false;}
    }
    static GameMain fixture(Unsafe memory,int ground)throws Exception{
        GameMain game=OriginalSpawnProbe.fixture(memory,0);Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.ground=ground;
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
        OriginalEnemyShotProbe.set(game,"m3d",manager);
        SceneMG scene=(SceneMG)memory.allocateInstance(SceneMG.class);scene.SndMgr=new Sound();OriginalEnemyShotProbe.set(game,"smg",scene);
        return game;
    }
    static SEnemyElem enemy(GameMain game)throws Exception{return ((SEnemyElem[])OriginalEnemyShotProbe.get(game,"enemyElems"))[0];}
    static void lifecycleRow(GameMain game,int kind,int value,int step)throws Exception{
        SEnemyElem e=enemy(game);ESVector p=(ESVector)OriginalEnemyShotProbe.get(game,"playerPos");
        System.out.println("wormLifecycle,"+kind+","+value+","+step+","+p.v[0]+","+p.v[1]+","+(-p.v[2])+","+e.pos.v[0]+","+e.pos.v[1]+","+(-e.pos.v[2])+","+e.ang.v[1]+","+e.ang.v[0]+","+e.life+","+(e.isEnable?1:0)+","+(e.isReservation?1:0)+","+(e.isDead?1:0)+","+(e.isFreeze?1:0)+","+e.actCode+","+(e.isActNow?1:0)+","+e.nSerialFrames+","+(e.isIgnoreBullet?1:0)+","+(e.worm_isFixTargetPos?1:0)+","+(e.worm_Attack?1:0)+","+e.worm_nWalkFrameCount+","+e.animCode+","+e.EnanimFrame+","+e.worm_targetPos.v[0]+","+e.worm_targetPos.v[1]+","+(-e.worm_targetPos.v[2]));
    }
    static void lifecycle(Unsafe memory)throws Exception{
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);
        Method drive=GameMain.class.getDeclaredMethod("DriveEnemy");drive.setAccessible(true);
        for(int kind=0;kind<6;kind++)for(int value:new int[]{0,1,2}){
            GameMain game=fixture(memory,0);SEnemyElem e=enemy(game);e.type=14;e.idx=0;e.life=kind==2||kind==3?0:400;e.maxLife=1000;e.lange=1000;
            e.isEnable=kind==1||kind==3||kind==4;e.isReservation=kind==5;e.isDead=kind==2;e.isFreeze=kind==2;
            e.isActNow=kind==3||kind==4;e.actCode=kind==0?0:kind==2||kind==3?502:kind==4?501:503;e.nSerialFrames=kind==0?0:kind==2?10:kind==3?3:7;
            e.pos.set(350,100,400);e.InitPos.set(50,80,100);e.ang.set(2,90,0);e.targetArea.set(50,100,100);e.worm_targetPos.set(250,100,450);
            e.worm_isFixTargetPos=kind==1||kind==4||kind==5;e.worm_Attack=kind==4;e.worm_nWalkFrameCount=11;e.isIgnoreBullet=kind==2||kind==3;
            e.animCode=kind==2||kind==3?2:kind==4?1:0;e.EnanimFrame=kind==2?9:kind==3?3:7;
            OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(0,700,500));OriginalEnemyShotProbe.set(game,"camPos",new ESVector(0,900,500));
            t_EVENTDATA event=new t_EVENTDATA();event.dwType=3;event.nParam[1]=value;event.szText="";OriginalEnemyShotProbe.set(game,"Event",new t_EVENTDATA[]{event});
            game.procEvent(0);lifecycleRow(game,kind,value,0);
            for(int frame=0;frame<9;frame++){
                float x=frame<3?0:frame<6?3000:100;OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(x,700,500));OriginalEnemyShotProbe.set(game,"camPos",new ESVector(x,900,500));OriginalEnemyShotProbe.set(game,"gameFrame",frame);
                order.invoke(game);drive.invoke(game);lifecycleRow(game,kind,value,frame+1);
            }
        }
    }
    static void triggerSignals(Unsafe memory)throws Exception{
        for(int enabled=0;enabled<2;enabled++)for(int reserved=0;reserved<2;reserved++)for(int lifetime:new int[]{-1,0,1,3,Integer.MIN_VALUE,Integer.MAX_VALUE}){
            GameMain game=fixture(memory,0);SEnemyElem e=enemy(game);e.type=14;e.isEnable=enabled!=0;e.isReservation=reserved!=0;e.isDead=true;
            t_TRIGGERDATA trigger=new t_TRIGGERDATA();trigger.dwType=4;trigger.nParam[0]=1;trigger.nAliveCounter=lifetime;OriginalEnemyShotProbe.set(game,"Trigger",new t_TRIGGERDATA[]{trigger});
            t_EVENTDATA event=new t_EVENTDATA();event.dwType=20;event.nParam[0]=1;event.nParam[1]=1;event.szText="";OriginalEnemyShotProbe.set(game,"Event",new t_EVENTDATA[]{event});
            for(int call=0;call<4;call++){
                if(call==2)e.isDead=true;game.EventFlag=0;game.procTrigger();
                System.out.println("wormSignal,"+enabled+","+reserved+","+lifetime+","+call+","+game.EventFlag+","+(e.isDead?1:0)+","+trigger.nAliveCounter);
            }
        }
    }
    static void sequences(Unsafe memory)throws Exception{
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);
        Method execute=GameMain.class.getDeclaredMethod("ExecReqAct",SEnemyElem.class);execute.setAccessible(true);
        String[] methods={"DWormStroll","DWormAttack","DWormDown","DWormMove","DWormReturn","DWormComeOut","DWormStop"};
        float[][] targets={{0,700,600},{600,700,0},{-800,700,-500},{350,700,470},{3500,700,500},{0,700,-600}};
        for(int pattern=0;pattern<6;pattern++){
            GameMain game=fixture(memory,0);SEnemyElem enemy=enemy(game);enemy.type=14;enemy.idx=0;enemy.isEnable=true;enemy.life=enemy.maxLife=1000;enemy.lange=1000;enemy.pos.set(pattern==4?1500:0,100,pattern==4?-800:0);enemy.targetArea.set(0,100,0);
            OriginalEnemyShotProbe.set(game,"nEnemyElems",1);
            for(int frame=0;frame<180;frame++){
                float[] p=targets[pattern==3?(frame/30)%targets.length:pattern];
                OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(p[0],p[1],p[2]));OriginalEnemyShotProbe.set(game,"gameFrame",frame);
                order.invoke(game);execute.invoke(game,enemy);
                Method act=GameMain.class.getDeclaredMethod(methods[enemy.actCode-500],SEnemyElem.class);act.setAccessible(true);act.invoke(game,enemy);
                System.out.println("wormSequence,"+pattern+","+frame+","+p[0]+","+p[1]+","+(-p[2])+","+enemy.actCode+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.ang.v[1]+","+enemy.ang.v[0]+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isActNow?1:0)+","+enemy.nSerialFrames+","+(enemy.isIgnoreBullet?1:0)+","+(enemy.worm_isFixTargetPos?1:0)+","+(enemy.worm_Attack?1:0)+","+(enemy.worm_isInTargetHigh?1:0)+","+enemy.worm_nWalkFrameCount+","+enemy.worm_targetPos.v[0]+","+enemy.worm_targetPos.v[1]+","+(-enemy.worm_targetPos.v[2]));
            }
        }
    }
    static void contacts(Unsafe memory)throws Exception{
        Method damage=GameMain.class.getDeclaredMethod("DriveEnemyForCollisionCommon");damage.setAccessible(true);
        for(float x:new float[]{0,100,299.75f,300,300.25f})for(float y:new float[]{0,100,299.75f,300})for(int mounted=0;mounted<2;mounted++)for(int ignored=0;ignored<2;ignored++)for(int defence:new int[]{0,1000})for(int hurt=0;hurt<2;hurt++){
            GameMain game=fixture(memory,0);SEnemyElem enemy=enemy(game);enemy.type=14;enemy.isEnable=true;enemy.life=1000;enemy.power_1=137;enemy.defence=defence;enemy.isIgnoreBullet=ignored!=0;
            OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(x,y,0));OriginalEnemyShotProbe.set(game,"playerLife",1000);OriginalEnemyShotProbe.set(game,"isPlayerIgnoreDamage",hurt!=0);OriginalEnemyShotProbe.set(game,"isPlayerRideVital",mounted!=0);
            SVitalElem suit=new SVitalElem();suit.life=4000;OriginalEnemyShotProbe.set(game,"pRideVital",suit);
            ESVector[] scratch=new ESVector[5];for(int i=0;i<5;i++)scratch[i]=new ESVector();OriginalEnemyShotProbe.set(game,"ForCollisionCommonVec",scratch);
            game.CollisionEnemiesAndPlayer();damage.invoke(game);
            System.out.println("wormContact,"+x+","+y+","+mounted+","+ignored+","+defence+","+hurt+","+OriginalEnemyShotProbe.get(game,"playerLife")+","+suit.life+","+enemy.life+","+OriginalEnemyShotProbe.get(game,"playerDum")+","+(enemy.isDum?1:0));
        }
    }
    static void damages(Unsafe memory)throws Exception{
        Method damage=GameMain.class.getDeclaredMethod("DriveEnemyForCollisionCommon");damage.setAccessible(true);
        for(int life:new int[]{100,1000})for(int amount:new int[]{1,200,500,1000})for(int ram=0;ram<2;ram++){
            GameMain game=fixture(memory,0);SEnemyElem enemy=enemy(game);enemy.type=14;enemy.isEnable=true;enemy.life=life;enemy.maxLife=1000;enemy.keepHeat=40;enemy.actCode=503;enemy.isHit=ram==0;enemy.isVitHit=ram!=0;enemy.subLifeAtHit=amount;
            ESVector[] scratch=new ESVector[5];for(int i=0;i<5;i++)scratch[i]=new ESVector();OriginalEnemyShotProbe.set(game,"ForCollisionCommonVec",scratch);
            SHeatElem[] heat=new SHeatElem[30];for(int i=0;i<30;i++)heat[i]=new SHeatElem();OriginalEnemyShotProbe.set(game,"heatElems",heat);
            OriginalEnemyShotProbe.set(game,"HeatScl",new ESVector[]{new ESVector(50,50,0),new ESVector(150,70,0)});
            damage.invoke(game);int count=0;for(SHeatElem drop:heat)if(drop.isEnable)count++;
            System.out.println("wormDamage,"+life+","+amount+","+ram+","+enemy.life+","+(enemy.isReqAct?enemy.reqActCode:0)+","+OriginalEnemyShotProbe.get(game,"nKillEnemies")+","+OriginalEnemyShotProbe.get(game,"NowPlayerPoint")+","+count+","+(count==0?0:heat[0].heatValue)+","+(enemy.isDum?1:0));
        }
    }
    static void samples(Unsafe memory)throws Exception{
        System.out.println("wormMathBackend,"+Transform.desktopMathOrigin());
        int[] actions={500,501,502,503,504,505,506};String[] methods={"DWormStroll","DWormAttack","DWormDown","DWormMove","DWormReturn","DWormComeOut","DWormStop"};
        for(int a=0;a<actions.length;a++){
            int duration=actions[a]==501?33:actions[a]==502?10:actions[a]==505?21:30;
            for(int frame=0;frame<duration;frame++)for(int bearing:new int[]{0,90,180,-90,37})for(int fixed=0;fixed<2;fixed++)for(int prior:actions[a]==500?new int[]{3,8}:new int[]{3})for(int ground:frame==0?new int[]{0,1,2,3,4}:new int[]{0,1})for(int pitch:actions[a]==503?new int[]{-2,0,2,90}:new int[]{0})for(int playerY:actions[a]==503&&frame==0?new int[]{100,700}:new int[]{700}){
                GameMain game=fixture(memory,ground);
                float px=bearing==90?500:bearing== -90?-500:bearing==37?350:0,pz=bearing==0?500:bearing==180?-500:bearing==37?470:0;
                OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(px,playerY,pz));OriginalEnemyShotProbe.set(game,"camPos",new ESVector(px,playerY+200,pz));
                SEnemyElem enemy=new SEnemyElem();enemy.type=14;enemy.idx=0;enemy.isEnable=enemy.isActNow=true;enemy.nSerialFrames=frame;enemy.pos.set(0,100,0);enemy.ang.set(pitch,fixed==1?90:0,0);enemy.prevPos.set(enemy.pos);
                enemy.targetArea.set(px*1.2f,100,pz*1.2f);enemy.lange=1000;enemy.worm_isFixTargetPos=fixed==1;enemy.worm_nWalkFrameCount=5;enemy.EnanimFrame=prior;
                enemy.spider_GeneratorPos.set(100,200,300);enemy.worm_targetPos.set(enemy.targetArea);
                Method method=GameMain.class.getDeclaredMethod(methods[a],SEnemyElem.class);method.setAccessible(true);method.invoke(game,enemy);
                System.out.println("wormAction,"+actions[a]+","+frame+","+bearing+","+fixed+","+prior+","+ground+","+pitch+","+playerY+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.ang.v[1]+","+enemy.ang.v[0]+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isActNow?1:0)+","+enemy.nSerialFrames+","+(enemy.isIgnoreBullet?1:0)+","+(enemy.worm_isFixTargetPos?1:0)+","+(enemy.worm_Attack?1:0)+","+(enemy.worm_isInTargetHigh?1:0)+","+enemy.worm_nWalkFrameCount+","+(enemy.isEnable?1:0)+","+(enemy.isFreeze?1:0));
                String effects="";int count=0;for(SSplashElem splash:(SSplashElem[])OriginalEnemyShotProbe.get(game,"splashElems"))if(splash.isEnable){++count;effects+=","+splash.type+","+splash.pos.v[0]+","+splash.pos.v[1]+","+(-splash.pos.v[2]);}
                Sound sound=(Sound)((SceneMG)OriginalEnemyShotProbe.get(game,"smg")).SndMgr;
                System.out.println("wormEffects,"+count+","+sound.count+","+sound.last+effects);
            }
        }
    }
}
