import java.lang.reflect.*;
import sun.misc.Unsafe;

// Build-only original-code oracle. Never constructs graphics, launches the game,
// changes its files or enters the distribution. Original JAR must precede SDK.
public final class OriginalLogicProbe {
    static Unsafe memory;
    static void set(Object object,String name,Object value)throws Exception{
        Field field=object.getClass().getDeclaredField(name);field.setAccessible(true);field.set(object,value);
    }
    static final class FixedRandom extends GRandom {
        int choice;
        @Override public int RunInt(int bound){return choice;}
    }
    public static void main(String[] args)throws Exception{
        Field unsafe=Unsafe.class.getDeclaredField("theUnsafe");unsafe.setAccessible(true);memory=(Unsafe)unsafe.get(null);
        GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
        set(game,"Point",new ESVector());set(game,"playerPos",new ESVector());
        FixedRandom random=new FixedRandom();set(game,"Ran",random);
        SGrenadeElem grenade=(SGrenadeElem)memory.allocateInstance(SGrenadeElem.class);set(game,"grenadeElems",new SGrenadeElem[]{grenade});
        SEnemyElem enemy=(SEnemyElem)memory.allocateInstance(SEnemyElem.class);enemy.pos=new ESVector();
        Method decide=GameMain.class.getDeclaredMethod("NevecInt",boolean.class,SEnemyElem.class);decide.setAccessible(true);
        System.out.println("pointDistance,dx,dy,dz,result");
        for(int[] delta:new int[][]{{0,0,2000},{1500,0,0},{100,700,2000}})
            System.out.println("pointDistance,"+delta[0]+","+delta[1]+","+delta[2]+","+game.PointDistance(new ESVector(delta[0],delta[1],delta[2]),new ESVector()));
        System.out.println("decision,character,found,movement,dx,dz,grenade,choice,action");
        int count=0;
        for(int character=0;character<3;character++)for(boolean found:new boolean[]{false,true})for(int movement:new int[]{0,11})
            for(int[] delta:new int[][]{{50,0},{599,0},{600,0},{999,0},{1000,0},{2000,0},{0,2000},{599,2000}})
            for(boolean active:new boolean[]{false,true})for(int choice=0;choice<100;choice++){
                enemy.NevecCharacter=(short)character;enemy.nevec_isFoundNow=found;enemy.moveType=(short)movement;enemy.pos.set(delta[0],0,delta[1]);grenade.isEnable=active;random.choice=choice;
                int action=(Integer)decide.invoke(game,found,enemy);
                System.out.println("decision,"+character+","+(found?1:0)+","+movement+","+delta[0]+","+delta[1]+","+(active?1:0)+","+choice+","+action);++count;
            }
        System.err.println("Original JAR decision calls: "+count);
        SEnemyElem[] slots=new SEnemyElem[28];for(int i=0;i<slots.length;i++)slots[i]=(SEnemyElem)memory.allocateInstance(SEnemyElem.class);
        slots[0]=enemy;set(game,"enemyElems",slots);enemy.type=14;enemy.isEnable=true;enemy.targetArea=new ESVector();
        enemy.Rival=(RivalPlayer)memory.allocateInstance(RivalPlayer.class);
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);
        Field frame=GameMain.class.getDeclaredField("gameFrame");frame.setAccessible(true);int worms=0;
        System.out.println("wormDecision,dx,dz,homeShift,walk,height,frame,index,action");
        for(int[] delta:new int[][]{{0,0},{349,0},{350,0},{449,0},{450,0},{499,0},{500,0},{999,0},{1000,0},{0,2499},{0,2500},{0,2501},{450,2000}})
            for(int home:new int[]{0,3000,3001})for(int walk:new int[]{30,31})for(boolean high:new boolean[]{false,true})for(int tick=0;tick<15;tick++)for(int index=0;index<5;index++){
                enemy.pos.set(delta[0],0,delta[1]);enemy.targetArea.set(delta[0]+home,0,delta[1]);enemy.idx=index;
                enemy.isReqAct=enemy.isReqActForce=enemy.isActNow=false;enemy.reqActCode=0;enemy.actCode=503;
                enemy.worm_nWalkFrameCount=walk;enemy.worm_isInTargetHigh=high;frame.setInt(game,tick);
                order.invoke(game);
                if(!enemy.isReqAct)throw new IllegalStateException("Worm decision did not request an action");
                System.out.println("wormDecision,"+delta[0]+","+delta[1]+","+home+","+walk+","+(high?1:0)+","+tick+","+index+","+enemy.reqActCode);++worms;
            }
        System.err.println("Original JAR worm decision calls: "+worms);
        enemy.type=11;enemy.MantisFlag=true;set(game,"TempOrderVec",new ESVector());int mantises=0;
        System.out.println("mantisDecision,dx,dz,choice,action");
        for(int[] delta:new int[][]{{0,0},{799,0},{800,0},{801,0},{0,800},{0,801},{500,625},{500,626},{2000,2000}})
            for(int choice=0;choice<100;choice++){
                enemy.pos.set(delta[0],0,delta[1]);enemy.isReqAct=enemy.isReqActForce=enemy.isActNow=false;
                enemy.reqActCode=0;enemy.actCode=201;random.choice=choice;order.invoke(game);
                if(!enemy.isReqAct)throw new IllegalStateException("Mantis decision did not request an action");
                System.out.println("mantisDecision,"+delta[0]+","+delta[1]+","+choice+","+enemy.reqActCode);++mantises;
            }
        System.err.println("Original JAR mantis decision calls: "+mantises);
        enemy.type=31;enemy.bvital_watchDir=new ESVector();int suits=0;
        for(int i=1;i<slots.length;i++)slots[i].pos=new ESVector(99999,0,99999);
        System.out.println("oldSuitDecision,dx,dz,alert,choice,crowd,action");
        for(int[] delta:new int[][]{{0,0},{800,0},{801,0},{1500,0},{1501,0},{0,1501},{500,625},{2000,0}})
            for(int crowd:new int[]{-1,0,1,2,3,4,5})for(int choice=0;choice<100;choice++){
                enemy.pos.set(delta[0],0,delta[1]);enemy.nevec_isFoundNow=false;enemy.nevec_isReqHitFound=true;
                enemy.isReqAct=enemy.isReqActForce=enemy.isActNow=false;enemy.reqActCode=0;enemy.actCode=1108;
                slots[1].pos.set(crowd<0?99999:delta[0]+100,0,crowd<0?99999:delta[1]);random.choice=crowd<0?choice:crowd;
                order.invoke(game);if(!enemy.isReqAct)throw new IllegalStateException("Old suit did not request action");
                System.out.println("oldSuitDecision,"+delta[0]+","+delta[1]+",1,"+choice+","+crowd+","+enemy.reqActCode);++suits;
            }
        slots[1].pos.set(99999,0,99999);
        for(int choice=0;choice<100;choice++){
            enemy.pos.set(4000,0,0);enemy.nevec_isFoundNow=true;enemy.isReqAct=enemy.isReqActForce=enemy.isActNow=false;
            enemy.reqActCode=0;enemy.actCode=1108;random.choice=choice;order.invoke(game);
            System.out.println("oldSuitDecision,4000,0,0,"+choice+",-1,"+enemy.reqActCode);++suits;
        }
        System.err.println("Original JAR old suit decision calls: "+suits);
        enemy.type=22;int newSuits=0;
        System.out.println("newSuitDecision,dx,dz,sourceArea,choice,action");
        for(int[] delta:new int[][]{{0,0},{599,0},{600,0},{601,0},{1700,0},{1701,0},{0,1701},{1200,1200}})
            for(int chapter:new int[]{1,7})for(int choice=0;choice<100;choice++){
                enemy.pos.set(delta[0],0,delta[1]);enemy.isReqAct=enemy.isReqActForce=enemy.isActNow=false;
                enemy.reqActCode=0;enemy.actCode=908;game.GmAreaNo=chapter;random.choice=choice;order.invoke(game);
                if(!enemy.isReqAct)throw new IllegalStateException("New suit did not request action");
                System.out.println("newSuitDecision,"+delta[0]+","+delta[1]+","+chapter+","+choice+","+enemy.reqActCode);++newSuits;
            }
        System.err.println("Original JAR new suit decision calls: "+newSuits);
        long forced=(((0x7fffffffL<<17)-0xb)*0xdfe05bcb1365L)&((1L<<48)-1);int draws=0;
        Field wrapped=GRandom.class.getDeclaredField("Ran");wrapped.setAccessible(true);GRandom rng=new GRandom();
        System.out.println("randomInt,seed,bound,index,value");
        for(long seed:new long[]{0,1,-1,1234,Long.MIN_VALUE,Long.MAX_VALUE,forced^0x5deece66dL})
            for(int bound:new int[]{1,2,6,9,100,1073741825,Integer.MAX_VALUE}){
                wrapped.set(rng,new java.util.Random(seed));
                for(int index=0;index<100;index++){System.out.println("randomInt,"+seed+","+bound+","+index+","+rng.RunInt(bound));++draws;}
            }
        System.err.println("Original JAR random calls: "+draws);
        enemy.type=10;enemy.spider_targetArea=new ESVector();enemy.lange=1000;enemy.PreLife=enemy.life=100;int spiders=0;
        System.out.println("spiderOrder,dx,dz,homeShift,alert,frames,surface,action,nextAlert,nextFrames");
        for(int x:new int[]{0,199,200,799,800})for(int z:new int[]{0,2000})for(int home:new int[]{0,999,1000})
            for(boolean alert:new boolean[]{false,true})for(int frames:new int[]{0,30,31})for(int surface:new int[]{10,12}){
                enemy.pos.set(x,0,z);enemy.spider_targetArea.set(x+home,0,z);enemy.MoveFlag=alert;enemy.MoveFrame=(short)frames;enemy.spider_adsorbState=surface;
                enemy.isReqAct=enemy.isReqActForce=enemy.isActNow=false;enemy.reqActCode=0;enemy.actCode=100;order.invoke(game);
                if(!enemy.isReqAct)throw new IllegalStateException("Spider did not request action");
                System.out.println("spiderOrder,"+x+","+z+","+home+","+(alert?1:0)+","+frames+","+surface+","+enemy.reqActCode+","+(enemy.MoveFlag?1:0)+","+enemy.MoveFrame);++spiders;
            }
        System.err.println("Original JAR spider order calls: "+spiders);
        enemy.type=23;enemy.Army=7;enemy.InitPos=new ESVector();enemy.TagPos=new ESVector();enemy.ang=new ESVector(0,180,0);enemy.nevec_watchDir=new ESVector();
        Mgr3d cyclopsManager=(Mgr3d)memory.allocateInstance(Mgr3d.class);set(cyclopsManager,"gm",game);set(cyclopsManager,"getAngTempAng1",new ESVector());set(cyclopsManager,"getAngTempAng2",new ESVector());set(game,"m3d",cyclopsManager);set(game,"TempOrderAng",new ESVector());
        ESVector cyclopsPlayer=new ESVector();set(game,"playerPos",cyclopsPlayer);int cyclopsCases=0;
        System.out.println("cyclopsDecision,found,open,previous,distance,home,choice,action");
        for(boolean found:new boolean[]{false,true})for(boolean open:new boolean[]{false,true})for(int previous:new int[]{0,1202,1203,1205})
            for(int distance:new int[]{0,999,1000,1001,2000,3000,4000})for(int home:new int[]{0,2000,2001})for(int choice=0;choice<100;choice++){
                enemy.pos.set();enemy.InitPos.set(home,0,0);cyclopsPlayer.set(0,0,distance);enemy.isGardState=open;enemy.PreMtn=previous;
                enemy.nevec_isFoundNow=false;enemy.nevec_isReqHitFound=found;enemy.isReqAct=enemy.isReqActForce=enemy.isActNow=false;enemy.reqActCode=0;random.choice=choice;
                order.invoke(game);if(!enemy.isReqAct||enemy.nevec_isFoundNow!=found)throw new IllegalStateException("Original Cyclops fixture did not reach its intended decision branch");
                System.out.println("cyclopsDecision,"+(found?1:0)+","+(open?1:0)+","+previous+","+distance+","+home+","+choice+","+enemy.reqActCode);++cyclopsCases;
            }
        System.err.println("Original JAR Cyclops decision calls: "+cyclopsCases);
        ESVector turnCurrent=new ESVector(),turnTarget=new ESVector();set(game,"playerAng",turnCurrent);set(game,"playerTargetAng",turnTarget);GameMain.ctrlMode=0;
        Method footTurn=GameMain.class.getDeclaredMethod("MoveMan3"),suitTurn=GameMain.class.getDeclaredMethod("MoveVital3");footTurn.setAccessible(true);suitTurn.setAccessible(true);
        int turns=0;System.out.println("playerTurn,vehicle,start,target,step,yaw");
        for(boolean vehicle:new boolean[]{false,true})for(float start:new float[]{-180,-179.9f,-135.5f,-90,0,37.9f,179.9f})for(float delta:new float[]{-180,-90,-20,-19.9f,0,19.9f,20,90,180}){
            float destination=vehicle?game.roundAng(start+delta):game.roundAng((int)(start+delta));turnCurrent.set(0,start,0);turnTarget.set(0,destination,0);
            // On foot, an unused state returns after yaw easing, before native
            // collision/animation calls. Idle suit with no movement also needs
            // no graphics. Neither routine nor the reference JAR is patched.
            set(game,"playerState",vehicle?1000:2);
            for(int tick=0;tick<5;tick++){(vehicle?suitTurn:footTurn).invoke(game);System.out.println("playerTurn,"+(vehicle?1:0)+","+start+","+destination+","+tick+","+turnCurrent.v[1]);++turns;}
        }
        System.err.println("Original JAR player turning steps: "+turns);
        set(game,"playerAnimUpperAng",new ESVector());
        Method poses=GameMain.class.getDeclaredMethod("DriveDummyManPause3");poses.setAccessible(true);
        Field poseCode=GameMain.class.getDeclaredField("playerAnimCode"),poseFrame=GameMain.class.getDeclaredField("playerAnimFrame");poseCode.setAccessible(true);poseFrame.setAccessible(true);
        System.out.println("playerReaction,state,frame,animation,animationFrame");
        for(int state:new int[]{30,40,32,42,60})for(int tick=0;tick<(state==60?19:state==30||state==40?6:25);tick++){
            set(game,"playerState",state);set(game,"playerStateContinueFrame",tick);poses.invoke(game);
            System.out.println("playerReaction,"+state+","+tick+","+poseCode.getInt(game)+","+poseFrame.getInt(game));
        }
        SceneMG scenes=(SceneMG)memory.allocateInstance(SceneMG.class);
        Field success=GameMain.class.getDeclaredField("isReqGoToJudge"),failure=GameMain.class.getDeclaredField("isReqGoToMissionFailed");success.setAccessible(true);failure.setAccessible(true);
        System.out.println("eventFlags,initial,flag,value,named,root,flags,success,failure");
        for(int initial:new int[]{0,-1,0x55555555,0xaaaaaaaa,Integer.MIN_VALUE})for(int flag=1;flag<=32;flag++)
            for(int value:new int[]{-1,0,1,2})for(boolean named:new boolean[]{false,true})for(int root:new int[]{0,28}){
                t_EVENTDATA[] events=new t_EVENTDATA[5];for(int index=0;index<events.length;index++){events[index]=new t_EVENTDATA();events[index].szText="";}
                events[0].dwType=root;events[0].nNext=1;
                events[1].dwType=20;events[1].nParam[0]=flag;events[1].nParam[1]=value;events[1].nNext=1;
                events[2].dwType=22;events[2].nParam[0]=flag;events[2].nNext=named?-100:1;events[2].nParam[5]=named?-200:2;
                events[3].dwType=2;events[3].dwEventNum=100;events[3].nParam[0]=1;
                events[4].dwType=2;events[4].dwEventNum=200;events[4].nParam[0]=0;
                set(game,"Event",events);game.EventFlag=initial;success.setBoolean(game,false);failure.setBoolean(game,false);game.procEvent(0);
                System.out.println("eventFlags,"+initial+","+flag+","+value+","+(named?1:0)+","+root+","+game.EventFlag+","+(success.getBoolean(game)?1:0)+","+(failure.getBoolean(game)?1:0));
            }
        Method advance=SceneMG.class.getDeclaredMethod("SetNextMission");advance.setAccessible(true);
        System.out.println("missionAdvance,chapter,mission,destination,nextChapter,nextMission");
        for(int chapter=0;chapter<8;chapter++)for(int mission=0;mission<AppGB.missionTotal[chapter];mission++){
            Helpetc.SetStage(chapter);Helpetc.SetMission(mission);
            int destination=(Integer)advance.invoke(scenes);
            System.out.println("missionAdvance,"+chapter+","+mission+","+destination+","+Helpetc.GetStage()+","+Helpetc.GetMission());
        }
    }
}
