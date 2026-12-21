import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Original request/target oracle, not a matrix or bullet-motion oracle. Full
// bullet pool lets untouched AddBullet return without SDK normalization/drawing.
public final class OriginalEnemyShotProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        int block,ground,visible;
        @Override public float Atan2(ESVector a,ESVector b){return 0;}
        @Override public void getAngFromDirection(ESVector out,ESVector direction){out.set(0,0,0);}
        @Override public void transform(ESVector out,Transform matrix,ESVector in){out.set(in);}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){ground++;p.set(a);return block==1;}
        @Override public boolean CollisionVisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){visible++;p.set(a);return block==2;}
    }
    static final class Random extends GRandom {
        int index,calls;
        @Override public int RunInt(int bound){if(bound!=9)throw new AssertionError("Unexpected history RNG bound");calls++;return index;}
    }
    static final class MuzzleManager extends Mgr3d {
        MuzzleManager(){super(0,0,null,null,null,null);}
        int yaw;
        @Override public float Atan2(ESVector a,ESVector b){return yaw;}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    static class DeathManager extends Mgr3d {
        DeathManager(){super(0,0,null,null,null,null);}
        @Override public void SetObjPos(int index,ESVector value){}
        @Override public void SetObjAng(int index,ESVector value){}
        @Override public void SetObjUpperAng(int index,ESVector value){}
        @Override public void SetObjMotion(int index,int value){}
        @Override public void SetObjAnimFrame(int index,int value){}
    }
    static final class PoseManager extends DeathManager {
        @Override public boolean GetElev(ESVector p,float x,float y,float z,int ceiling){return false;}
        @Override public float Atan2(ESVector a,ESVector b){return 90;}
        @Override public void getAngFromDirection(ESVector out,ESVector direction){out.set(0,90,0);}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionVisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    static final class WallManager extends Mgr3d {
        WallManager(){super(0,0,null,null,null,null);}
        int mode,floors;
        void hit(ESVector a,ESVector b,ESVector p,float x){float t=(x-a.v[0])/(b.v[0]-a.v[0]);p.set(x,a.v[1]+(b.v[1]-a.v[1])*t,a.v[2]+(b.v[2]-a.v[2])*t);}
        @Override public boolean GetElev(ESVector p,int ceiling){floors++;if(mode==1)return false;p.v[1]=mode==2||mode==7?75.75f:0;return p.v[1]<=ceiling;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(mode>=6){float y=mode==6?0:80;if(a.v[1]<=y||b.v[1]>y)return false;float t=(y-a.v[1])/(b.v[1]-a.v[1]);p.set(a.v[0]+(b.v[0]-a.v[0])*t,y,0);n.set(0,-4096,0);return true;}
            if(mode<3)return false;hit(a,b,p,10);n.set(-4096,0,0);return true;}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(mode<4||mode>=6)return false;hit(a,b,p,mode==4?10.25f:5);n.set(4096,0,0);return true;}
    }
    static final class SenseManager extends Mgr3d {
        SenseManager(){super(0,0,null,null,null,null);}
        float bearing;
        @Override public float Atan2(ESVector a,ESVector b){return bearing;}
        // getAngFromDirection itself remains untouched. Its scratch atan
        // results are discarded; use a conspicuous sentinel to prove that.
        @Override public float Atan2(float a,float b){return 127.25f;}
    }
    static final class Choice extends GRandom {
        @Override public int RunInt(int bound){if(bound!=100)throw new AssertionError("Unexpected decision RNG bound");return 0;}
    }
    static final class ContactManager extends DeathManager {
        int bearing;
        @Override public float Atan2(ESVector a,ESVector b){return bearing;}
    }
    static final class SilentSound extends AppSndMgr {
        @Override public void PlaySE(int index){}
    }
    static final class SuitMoveManager extends DeathManager {
        int floor,wall;
        @Override public boolean GetElev(ESVector p,int ceiling){if(floor==0||ceiling<75.75f)return false;p.v[1]=75.75f;return true;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(wall==0||a.v[0]==b.v[0])return false;float t=(10-a.v[0])/(b.v[0]-a.v[0]);if(t<0||t>1)return false;
            p.set(10,a.v[1]+(b.v[1]-a.v[1])*t,a.v[2]+(b.v[2]-a.v[2])*t);n.set(-4096,0,0);return true;}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    static void mathFields(Unsafe memory,Mgr3d manager,GameMain game)throws Exception{
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
    }
    static final class IdleManager extends DeathManager {
        @Override public boolean GetElev(ESVector p,float x,float y,float z,int ceiling){throw new AssertionError("Empty suit elevation helper unexpectedly queried terrain");}
    }
    static void set(GameMain game,String name,Object value)throws Exception{Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);f.set(game,value);}
    static Object get(GameMain game,String name)throws Exception{Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);return f.get(game);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        float[][] contactPoints={{0,0},{274.75f,0},{275,0},{260,99},{250,99.75f},{0,99.75f},{0,100},{0,-100},{0,500}};
        for(int type:new int[]{22,31})for(int sample=0;sample<25;sample++){
            int scenario=sample<18?0:sample-17,mounted=sample<18?sample%2:0;float[] point=sample<18?contactPoints[sample/2]:new float[]{100,0};
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==ESVector.class){field.setAccessible(true);field.set(game,new ESVector());}
            ContactManager manager=(ContactManager)memory.allocateInstance(ContactManager.class);manager.bearing=scenario==7?180:0;set(game,"m3d",manager);
            SceneMG scene=(SceneMG)memory.allocateInstance(SceneMG.class);scene.SndMgr=(AppSndMgr)memory.allocateInstance(SilentSound.class);set(game,"smg",scene);
            set(game,"playerLife",scenario==1?100:1000);set(game,"playerDum",19);set(game,"gameFrame",1);set(game,"playerPos",new ESVector(point[0],point[1],0));
            set(game,"isPlayerRideVital",mounted!=0);set(game,"isPlayerIgnoreDamage",scenario==5);set(game,"isPlayerHitThisFrame",scenario==6?1:0);
            SVitalElem vehicle=new SVitalElem();vehicle.life=1000;set(game,"pRideVital",vehicle);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<enemies.length;i++)enemies[i]=new SEnemyElem();
            SEnemyElem enemy=enemies[0];enemy.type=type;enemy.isEnable=scenario!=4;enemy.isIgnoreBullet=scenario==3;enemy.power_1=scenario==2?0:137;enemy.power_2=911;set(game,"enemyElems",enemies);
            game.CollisionEnemiesAndPlayer();
            System.out.println("suitContact,"+type+","+point[0]+","+point[1]+","+mounted+","+scenario+","+get(game,"playerLife")+","+get(game,"playerDum")+","+get(game,"playerState")+","+get(game,"playerStateRestFrame")+","+vehicle.life);
        }
        // Movement uses untouched real bearings and the maintained desktop
        // matrix implementation. This does not certify proprietary SDK math.
        // Height-driven/shared firing scratch matrices retain separate scope.
        int[] suitActions={900,904,905,906,907,1100,1102,1103,1104,1105,1106,1107};
        String[] suitMethods={"DBandaroVitalMoveOnly","DBandaroVitalApproach","DBandaroVitalGoaway","DBandaroVitalMoveRight","DBandaroVitalMoveLeft","DVitalMoveOnly","DVitalMoveAndShot","DVitalStandShot","DVitalApproach","DVitalGoaway","DVitalMoveRight","DVitalMoveLeft"};
        Transform.desktopMath=true;
        for(int index=0;index<suitActions.length;index++){
            int action=suitActions[index],type=action<1000?22:31;int[] frames=action==900||action==902||action==903||action==1100||action==1102||action==1103?new int[]{0}:action==906||action==907?new int[]{0,7,15}:action==1106||action==1107?new int[]{0,6,13}:new int[]{0,4,9};
            for(int frame:frames)for(int bearing:new int[]{0,90,180,270,33,-137})for(int upper:new int[]{0,-100})for(int floor=0;floor<2;floor++)for(int wall=0;wall<2;wall++)for(int boundary=0;boundary<2;boundary++)for(int clock:action==900?new int[]{0,3,4,100}:new int[]{100+frame}){
                GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
                for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
                SuitMoveManager manager=(SuitMoveManager)memory.allocateInstance(SuitMoveManager.class);mathFields(memory,manager,game);manager.floor=floor;manager.wall=wall;set(game,"m3d",manager);set(game,"Ran",new Random());set(game,"frame",clock);set(game,"gameFrame",clock);
                double radians=bearing*Math.PI/180;ESVector target=new ESVector((float)(Math.sin(radians)*10000),100,(float)(Math.cos(radians)*10000));set(game,"playerPos",target);set(game,"playerPrevPos",target);
                set(game,"WallPos",new ESVector());set(game,"WallDis",boundary==0?10000:1);set(game,"playerFootDownLevel",7);
                SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<bullets.length;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}set(game,"bulletElems",bullets);
                SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<specs.length;i++)specs[i]=new SWeaponData();set(game,"weaponDatas",specs);
                ESVector[] history=new ESVector[10];for(int i=0;i<history.length;i++)history[i]=new ESVector();set(game,"player10PrevPos",history);
                SEnemyElem enemy=new SEnemyElem();enemy.type=type;enemy.idx=1;enemy.isEnable=enemy.isActNow=true;enemy.nSerialFrames=frame;enemy.EnemyUpLevel=upper;enemy.pos.set(0,100,0);enemy.prevPos.set(enemy.pos);enemy.ang.set(0,bearing,0);enemy.bvital_watchDir.set(enemy.ang);enemy.bvital_moveContinueCount=5;enemy.nevec_isFoundNow=true;enemy.bvital_weapons=new SPlayerWeapon[]{new SPlayerWeapon(),new SPlayerWeapon()};
                Method method=GameMain.class.getDeclaredMethod(suitMethods[index],SEnemyElem.class);method.setAccessible(true);method.invoke(game,enemy);
                System.out.println("suitMove,"+type+","+action+","+frame+","+bearing+","+upper+","+floor+","+wall+","+boundary+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isActNow?1:0)+","+clock+","+enemy.ang.v[1]);
            }
        }
        Transform.desktopMath=false;
        for(int action:new int[]{710,711,716,717})for(boolean found:new boolean[]{false,true})for(int frame:new int[]{0,4,9})for(int pose:new int[]{0,3,6}){
            if(action==716&&frame!=0)continue;
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            set(game,"m3d",memory.allocateInstance(PoseManager.class));set(game,"Ran",new Random());
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<bullets.length;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}set(game,"bulletElems",bullets);
            SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<specs.length;i++)specs[i]=new SWeaponData();set(game,"weaponDatas",specs);
            ESVector[] history=new ESVector[10];for(int i=0;i<history.length;i++)history[i]=new ESVector();set(game,"player10PrevPos",history);
            SEnemyElem enemy=new SEnemyElem();enemy.type=15;enemy.isEnable=enemy.isActNow=true;enemy.nSerialFrames=frame;enemy.animCode=pose;enemy.EnanimFrame=7;enemy.nevec_isFoundNow=found;enemy.LookAroundCnt=7;enemy.ang.set(0,150,0);enemy.DrawAng.set(0,113,0);enemy.nevec_weapon=new SPlayerWeapon();
            Method method;
            if(action==716){method=GameMain.class.getDeclaredMethod("DNevecLookAround",SEnemyElem.class);method.setAccessible(true);method.invoke(game,enemy);}
            else{method=GameMain.class.getDeclaredMethod(action==717?"DCNevecShotSomeFrames":"DCNevecStopSomeFrames",SEnemyElem.class,int.class);method.setAccessible(true);method.invoke(game,enemy,action==711?20:10);}
            System.out.println("soldierPose,"+action+","+(found?1:0)+","+frame+","+pose+","+enemy.animCode+","+enemy.EnanimFrame+","+enemy.DrawAng.v[1]);
        }
        // Scripted idle/watch states: supplied bearing, no-op object setters,
        // no floor queries expected (both elevation helpers are empty).
        for(int type:new int[]{22,31})for(int frame:type==22?new int[]{0,4,18,19}:new int[]{0})
            for(int look:type==22?new int[]{0}:new int[]{0,19,20,59,60,79,80})for(boolean found:new boolean[]{false,true})for(boolean hit:new boolean[]{false,true})for(int facing:new int[]{-179,0,179}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            IdleManager idle=(IdleManager)memory.allocateInstance(IdleManager.class);mathFields(memory,idle,game);set(game,"m3d",idle);set(game,"playerPrevPos",new ESVector(10013,100,23));set(game,"playerAnimCode",17);
            SEnemyElem enemy=new SEnemyElem();enemy.type=type;enemy.isEnable=enemy.isActNow=true;enemy.nSerialFrames=frame;enemy.animCode=2;enemy.EnanimFrame=7;
            enemy.pos.set(13,100,23);enemy.prevPos.set(enemy.pos);enemy.ang.set(0,facing,0);enemy.bvital_watchDir.set(enemy.ang);enemy.EnemyUpLevel=-100;
            enemy.LookAroundCnt=look;enemy.bvital_moveContinueCount=5;enemy.nevec_isFoundNow=found;enemy.nevec_isReqHitFound=hit;
            Method method=GameMain.class.getDeclaredMethod(type==22?"DBandaroVitalNotMove":"DVitalAllound",SEnemyElem.class);method.setAccessible(true);method.invoke(game,enemy);
            System.out.println("suitIdle,"+type+","+frame+","+look+","+(found?1:0)+","+(hit?1:0)+","+facing+","+enemy.ang.v[1]+","+enemy.animCode+","+enemy.EnanimFrame+","+enemy.LookAroundCnt+","+enemy.bvital_moveContinueCount+","+(enemy.isActNow?1:0)+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+get(game,"playerAnimCode"));
        }
        for(int type:new int[]{15,31})for(boolean found:new boolean[]{false,true})for(boolean hit:new boolean[]{false,true})for(float distance:new float[]{0,1999.75f,2000,2999.75f,3000,4000})
            for(float bearing:new float[]{-179.75f,-45.25f,-44.75f,0,44.75f,45.25f,179.75f})for(float facing:new float[]{0,179.75f}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==ESVector.class){field.setAccessible(true);field.set(game,new ESVector());}
            SenseManager manager=(SenseManager)memory.allocateInstance(SenseManager.class);manager.bearing=bearing;
            for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==GameMain.class)field.set(manager,game);}
            set(game,"m3d",manager);set(game,"Ran",new Choice());set(game,"grenadeElems",new SGrenadeElem[]{new SGrenadeElem()});set(game,"playerPos",new ESVector(0,distance,0));
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<enemies.length;i++){enemies[i]=new SEnemyElem();enemies[i].pos.set(30000,0,30000);}
            SEnemyElem enemy=enemies[1];enemy.pos.set();enemy.idx=1;enemy.type=type;enemy.moveType=11;enemy.isEnable=true;enemy.nevec_isFoundNow=found;enemy.nevec_isReqHitFound=hit;enemy.ang.set(0,facing,0);set(game,"enemyElems",enemies);
            Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);order.invoke(game);
            if(enemy.nevec_isReqHitFound||!enemy.isReqAct)throw new AssertionError("Original awareness did not consume hit/request an action");
            System.out.println((type==15?"soldierSense,":"oldSuitSense,")+(found?1:0)+","+(hit?1:0)+","+distance+","+bearing+","+facing+","+(enemy.nevec_isFoundNow?1:0)+","+enemy.reqActCode);
        }
        // Real world-coordinate perception: no bearing or direction overrides.
        // Keeps the original Mgr3d axis substitutions, quadrant constants,
        // float distance and DriveEnemyOrderCommon decision dispatch intact.
        for(int type:new int[]{15,31})for(boolean found:new boolean[]{false,true})for(boolean hit:new boolean[]{false,true})
            for(float[] position:new float[][]{{0,0,0},{0,0,1900},{0,0,-1900},{1900,0,0},{-1900,0,0},{1343.5f,0,-1343.5f},{-1343.5f,0,-1343.5f},{1343.5f,0,1343.5f},{-1343.5f,0,1343.5f},{1,1999.75f,-1},{0,2000,0},{0,3000,0}})
            for(float facing:new float[]{-179.75f,-135,-90,-45,0,45,90,135,179.75f}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==ESVector.class){field.setAccessible(true);field.set(game,new ESVector());}
            Mgr3d manager=(Mgr3d)memory.allocateInstance(Mgr3d.class);
            for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==GameMain.class)field.set(manager,game);}
            set(game,"m3d",manager);set(game,"Ran",new Choice());set(game,"grenadeElems",new SGrenadeElem[]{new SGrenadeElem()});set(game,"playerPos",new ESVector(position[0],position[1],-position[2]));
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<enemies.length;i++){enemies[i]=new SEnemyElem();enemies[i].pos.set(30000,0,30000);}
            SEnemyElem enemy=enemies[1];enemy.pos.set();enemy.idx=1;enemy.type=type;enemy.moveType=11;enemy.isEnable=true;enemy.nevec_isFoundNow=found;enemy.nevec_isReqHitFound=hit;enemy.ang.set(0,facing,0);set(game,"enemyElems",enemies);
            Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);order.invoke(game);
            if(enemy.nevec_isReqHitFound||!enemy.isReqAct)throw new AssertionError("Original world awareness dispatch did not finish");
            System.out.println("worldSense,"+type+","+(found?1:0)+","+(hit?1:0)+","+position[0]+","+position[1]+","+position[2]+","+facing+","+(enemy.nevec_isFoundNow?1:0));
        }
        for(int mode=0;mode<8;mode++)for(int upper:new int[]{0,-50,-100})for(int boundary:new int[]{0,1}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==ESVector.class){field.setAccessible(true);field.set(game,new ESVector());}
            WallManager manager=(WallManager)memory.allocateInstance(WallManager.class);manager.mode=mode;set(game,"m3d",manager);
            set(game,"WallPos",new ESVector());set(game,"WallDis",boundary==0?10000:1);set(game,"playerFootDownLevel",7);
            SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.isActNow=true;enemy.pos.set(0,100,0);enemy.prevPos.set(enemy.pos);enemy.EnemyUpLevel=upper;
            Method step=GameMain.class.getDeclaredMethod("DCSpiderCollisionWall",SEnemyElem.class,ESVector.class);step.setAccessible(true);step.invoke(game,enemy,new ESVector(25,0,0));
            System.out.println("soldierWall,"+mode+","+upper+","+boundary+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+(enemy.isWallHit?1:0)+","+(enemy.isActNow?1:0));
        }
        for(int type:new int[]{15,22,31})for(int frame=0;frame<6;frame++)for(int history:new int[]{0,4,8})for(int ready=0;ready<2;ready++)for(int block=0;block<3;block++)for(int found=0;found<2;found++){
            if(type!=15&&found==0)continue;
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field f:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(f.getModifiers())){
                f.setAccessible(true);if(f.getType()==ESVector.class)f.set(game,new ESVector());if(f.getType()==Transform.class)f.set(game,new Transform());}
            Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.block=block;Random random=new Random();random.index=history;set(game,"m3d",manager);set(game,"Ran",random);set(game,"gameFrame",frame);
            ESVector[] positions=new ESVector[10];for(int i=0;i<10;i++)positions[i]=new ESVector(i*13,125+i*7,6000-i*19);set(game,"player10PrevPos",positions);
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<20;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}set(game,"bulletElems",bullets);
            SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<5;i++)specs[i]=new SWeaponData();set(game,"weaponDatas",specs);
            SEnemyElem enemy=new SEnemyElem();enemy.type=type;enemy.nevec_isFoundNow=found!=0;enemy.nevec_weapon=new SPlayerWeapon();enemy.nevec_weapon.isEnableShot=ready!=0;
            enemy.bvital_weapons=new SPlayerWeapon[]{new SPlayerWeapon(),new SPlayerWeapon()};for(SPlayerWeapon weapon:enemy.bvital_weapons)weapon.isEnableShot=ready!=0;
            boolean[] fired={true};String name=type==15?"DNevecShotCommon":type==22?"DBandaroVitalShotCommon":"DVitalShotCommon";
            if(type==15){Method shot=GameMain.class.getDeclaredMethod(name,SEnemyElem.class,boolean[].class,int.class);shot.setAccessible(true);shot.invoke(game,enemy,fired,0);}
            else{Method shot=GameMain.class.getDeclaredMethod(name,SEnemyElem.class,boolean[].class);shot.setAccessible(true);shot.invoke(game,enemy,fired);}
            ESVector target=(ESVector)get(game,type==15?"bulletTargetPos":"BanVitVec");
            System.out.println("enemyShot,"+type+","+frame+","+history+","+ready+","+block+","+found+","+(fired[0]?1:0)+","+random.calls+","+manager.ground+","+manager.visible+","+target.v[0]+","+target.v[1]+","+(-target.v[2]));
        }
        // Fresh identity scratch matrix and quarter-turn input bearing only.
        // New-suit height equals yaw here, exposing the original pos.Y rotation
        // operand without claiming it is the correct facing for arbitrary poses.
        for(int type:new int[]{22,31})for(int yaw:new int[]{0,90,180,270})for(int side=0;side<2;side++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field f:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(f.getModifiers())){
                f.setAccessible(true);if(f.getType()==ESVector.class)f.set(game,new ESVector());if(f.getType()==Transform.class)f.set(game,new Transform());}
            MuzzleManager manager=(MuzzleManager)memory.allocateInstance(MuzzleManager.class);manager.yaw=yaw;set(game,"m3d",manager);
            Random random=new Random();set(game,"Ran",random);set(game,"gameFrame",side==0?2:0);
            ESVector[] history=new ESVector[10];for(int i=0;i<10;i++)history[i]=new ESVector(1000,1000,1000);set(game,"player10PrevPos",history);
            SEnemyElem enemy=new SEnemyElem();enemy.type=type;enemy.pos.set(75.25f,type==22?yaw:73.5f,-137.75f);
            enemy.bvital_weapons=new SPlayerWeapon[]{new SPlayerWeapon(),new SPlayerWeapon()};
            Method shot=GameMain.class.getDeclaredMethod(type==22?"DBandaroVitalShotCommon":"DVitalShotCommon",SEnemyElem.class,boolean[].class);shot.setAccessible(true);shot.invoke(game,enemy,new boolean[1]);
            ESVector muzzle=(ESVector)get(game,"BanVitPos");
            System.out.println("enemyMuzzle,"+type+","+yaw+","+side+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+muzzle.v[0]+","+muzzle.v[1]+","+(-muzzle.v[2]));
        }
        for(int type:new int[]{22,31})for(int yaw:new int[]{0,90,180,270})for(int frame=0;frame<(type==22?25:13);frame++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){
                field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            set(game,"m3d",memory.allocateInstance(DeathManager.class));
            SSnowSplashElem[] effects=new SSnowSplashElem[20];for(int i=0;i<effects.length;i++)effects[i]=new SSnowSplashElem();set(game,"snowSplashElems",effects);
            SEnemyElem enemy=new SEnemyElem();enemy.type=type;enemy.isEnable=true;enemy.pos.set(137,200,299);enemy.bvital_watchDir.set(0,yaw,0);enemy.nSerialFrames=frame;
            Method death=GameMain.class.getDeclaredMethod(type==22?"DBandaroVitalDead":"DVitalDead",SEnemyElem.class);death.setAccessible(true);death.invoke(game,enemy);
            int count=0;for(SSnowSplashElem effect:effects)if(effect.isEnable)count++;
            String row="enemyDeath,"+type+","+yaw+","+frame+","+(enemy.isEnable?1:0)+","+enemy.animCode+","+enemy.EnanimFrame+","+count;
            for(SSnowSplashElem effect:effects)if(effect.isEnable)row+=","+effect.type+","+effect.pos.v[0]+","+effect.pos.v[1]+","+(-effect.pos.v[2]);
            System.out.println(row);
        }
        for(int frame=0;frame<19;frame++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);set(game,"m3d",memory.allocateInstance(DeathManager.class));
            SEnemyElem enemy=new SEnemyElem();enemy.type=15;enemy.isEnable=enemy.isActNow=true;enemy.isHit=true;enemy.subLifeAtHit=10;
            enemy.nSerialFrames=frame;enemy.upperAng.set(20,30,40);
            Method death=GameMain.class.getDeclaredMethod("DNevecDead",SEnemyElem.class);death.setAccessible(true);death.invoke(game,enemy);
            if(enemy.upperAng.v[0]!=0||enemy.upperAng.v[1]!=0||enemy.upperAng.v[2]!=0||enemy.isHit||enemy.subLifeAtHit!=0)
                throw new IllegalStateException("Original soldier death did not clear upper pose and collision damage");
            System.out.println("soldierDeath,"+frame+","+(enemy.isEnable?1:0)+","+(enemy.isFreeze?1:0)+","+enemy.animCode+","+enemy.EnanimFrame);
        }
    }
}
