import java.lang.reflect.*;
import java.util.concurrent.atomic.AtomicLong;
import sun.misc.Unsafe;
import java.io.*;
import java.util.*;
import java.util.zip.*;
import com.docomostar.ui.util3d.Transform;

// Original action/order/damage methods and both original Mgr3d bearing helpers.
// Only SDK atan-in-degrees/conversions, sound and unused splash normalization
// are adapters. No original game files, source methods or inputs are patched.
public final class OriginalQueenProbe {
    static final float[][] PLAYERS={{0,0,4000},{4000,0,0},{-1000,0,-3000},{500,0,2000}};
    static final String[] METHODS={"DQueenMantisIdle","DQueenMantisDead","DQueenMantisTurnR90","DQueenMantisTurnL90","DQueenMantisTurnR180","DQueenMantisTurnL180","DQueenMantisRSweep","DQueenMantisLSweep","DQueenMantisDamageForward","DQueenMantisDamageBackward","DQueenMantisRAtkLength","DQueenMantisLAtkLength","DQueenMantisRAtkFront","DQueenMantisLAtkFront","DQueenMantisDownWakeup"};
    static final int[] DURATIONS={75,72,44,44,56,56,76,76,36,36,56,56,36,36,88};
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        @Override public void normalize3D(ESVector out,ESVector in,float length){out.set();}
    }
    static final class Sound extends AppSndMgr {int calls;@Override public void PlaySE(int index){if(index==6)return;if(index!=22)throw new AssertionError("Unexpected Queen sound "+index);calls++;}}
    static SBone bones()throws Exception{
        Map<String,byte[]> files=new HashMap<>();try(ZipInputStream zip=new ZipInputStream(Objects.requireNonNull(OriginalQueenProbe.class.getResourceAsStream("/QueenBone.jar")))){
            for(ZipEntry entry;(entry=zip.getNextEntry())!=null;)files.put(entry.getName(),zip.readAllBytes());}
        SBone bank=new SBone(null);bank.BoneInfo=new _Bone[16];
        for(int pose=0;pose<16;pose++){
            DataInputStream stream=new DataInputStream(new ByteArrayInputStream(Objects.requireNonNull(files.get(SBone.MTN_NAME[16][pose]))));
            _Bone bone=new _Bone(null);bank.BoneInfo[pose]=bone;int points=stream.readInt();if(points<5||points>128)throw new AssertionError("Invalid original Queen point count");bone.BonePos=new ESVector[points][];
            for(int point=0;point<points;point++){int frames=stream.readInt(),name=stream.readInt();if(frames<1||frames>10000||name<0||name>1024)throw new AssertionError("Invalid original Queen point envelope");stream.readNBytes(name);bone.BonePos[point]=new ESVector[frames];
                for(int frame=0;frame<frames;frame++)bone.BonePos[point][frame]=new ESVector(stream.readShort(),stream.readShort(),stream.readShort());}
            if(stream.available()!=0)throw new AssertionError("Original Queen point bank has trailing bytes");
        }return bank;
    }
    static GameMain fixture(Unsafe memory,int layout,int yaw)throws Exception{
        GameMain game=OriginalSpawnProbe.fixture(memory,0);Manager manager=(Manager)memory.allocateInstance(Manager.class);
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());if(field.getType()==GameMain.class)field.set(manager,game);}
        OriginalEnemyShotProbe.set(game,"m3d",manager);OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(PLAYERS[layout][0],PLAYERS[layout][1],PLAYERS[layout][2]));
        SceneMG scene=(SceneMG)memory.allocateInstance(SceneMG.class);scene.SndMgr=(AppSndMgr)memory.allocateInstance(Sound.class);OriginalEnemyShotProbe.set(game,"smg",scene);
        ESVector[] vectors=new ESVector[5];for(int i=0;i<5;i++)vectors[i]=new ESVector();OriginalEnemyShotProbe.set(game,"ForCollisionCommonVec",vectors);
        SEnemyElem queen=((SEnemyElem[])OriginalEnemyShotProbe.get(game,"enemyElems"))[0];queen.type=20;queen.isEnable=true;queen.isActNow=true;queen.pos.set(30,500,40);queen.ang.set(0,yaw,0);queen.isEnableBossLifeConpane=1;queen.life=queen.maxLife=5000;
        return game;
    }
    static SEnemyElem queen(GameMain game)throws Exception{return ((SEnemyElem[])OriginalEnemyShotProbe.get(game,"enemyElems"))[0];}
    static void action(GameMain game,SEnemyElem queen)throws Exception{Method method=GameMain.class.getDeclaredMethod(METHODS[queen.actCode-600],SEnemyElem.class);method.setAccessible(true);method.invoke(game,queen);}
    static String result(GameMain game,SEnemyElem q)throws Exception{
        Sound sound=(Sound)((SceneMG)OriginalEnemyShotProbe.get(game,"smg")).SndMgr;
        return q.pos.v[0]+","+q.pos.v[1]+","+(-q.pos.v[2])+","+q.ang.v[1]+","+q.animCode+","+q.EnanimFrame+","+(q.isActNow?1:0)+","+q.nSerialFrames+","+(q.isIgnoreBullet?1:0)+","+(q.isEnable?1:0)+","+(q.isFreeze?1:0)+","+q.isEnableBossLifeConpane+","+sound.calls;
    }
    static void run(Unsafe memory)throws Exception{
        for(int index=0;index<METHODS.length;index++)for(int frame=0;frame<DURATIONS[index];frame++){
            if(index==0&&frame!=0&&frame!=1&&frame!=74)continue;
            for(int layout=0;layout<PLAYERS.length;layout++)for(int yaw:new int[]{-179,0,179}){
                GameMain game=fixture(memory,layout,yaw);SEnemyElem q=queen(game);q.actCode=index+600;q.nSerialFrames=frame;action(game,q);
                System.out.println("queenAction,"+(index+600)+","+frame+","+layout+","+yaw+","+result(game,q));
            }
        }
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);Method execute=GameMain.class.getDeclaredMethod("ExecReqAct",SEnemyElem.class);execute.setAccessible(true);
        int[] choices={0,4,5,9,10,29,30,39,40,49,50,74,75,79,80,84,85,89,90,94,95,99};
        for(int layout=0;layout<PLAYERS.length;layout++)for(int yaw:new int[]{-179,0,179})for(int start:new int[]{0,20,21})for(boolean active:new boolean[]{false,true})for(int choice:choices){
            long seed=0;while(new java.util.Random(seed).nextInt(100)!=choice)seed++;
            GameMain game=fixture(memory,layout,yaw);SEnemyElem q=queen(game);q.isActNow=active;q.actCode=active?606:600;q.nSerialFrames=active?10:0;
            OriginalEnemyShotProbe.set(game,"QueenCnt",start);OriginalEnemyShotProbe.set(game,"isQueenStart",start==21);
            OriginalSuitOrderProbe.TraceRandom random=new OriginalSuitOrderProbe.TraceRandom(seed);GRandom wrapper=new GRandom();OriginalSpiderProbe.wrapped.set(wrapper,random);OriginalEnemyShotProbe.set(game,"Ran",wrapper);
            order.invoke(game);execute.invoke(game,q);action(game,q);long rng=((AtomicLong)memory.getObject(random,OriginalSpiderProbe.seedOffset)).get();
            System.out.println("queenOrder,"+layout+","+yaw+","+start+","+(active?1:0)+","+seed+","+OriginalEnemyShotProbe.get(game,"QueenCnt")+","+rng+","+q.actCode+","+result(game,q));
        }
        Method damage=GameMain.class.getDeclaredMethod("DriveEnemyForCollisionCommon");damage.setAccessible(true);
        for(int layout=0;layout<PLAYERS.length;layout++)for(int yaw:new int[]{-179,0,179})for(int amount:new int[]{199,200,800,5000})for(int accumulated:new int[]{0,2600})for(int flags=0;flags<4;flags++){
            GameMain game=fixture(memory,layout,yaw);SEnemyElem q=queen(game);q.isHit=true;q.subLifeAtHit=amount;q.actCode=600;
            OriginalEnemyShotProbe.set(game,"isQueenDownLife",accumulated);OriginalEnemyShotProbe.set(game,"isQueenDown2",flags&1);OriginalEnemyShotProbe.set(game,"isQueenDown",flags>>1);
            damage.invoke(game);
            System.out.println("queenDamage,"+layout+","+yaw+","+amount+","+accumulated+","+flags+","+q.life+","+OriginalEnemyShotProbe.get(game,"isQueenDownLife")+","+OriginalEnemyShotProbe.get(game,"isQueenDown2")+","+OriginalEnemyShotProbe.get(game,"isQueenDown")+","+(q.isReqAct?q.reqActCode:0)+","+(q.queen_dead_motion?1:0)+","+OriginalEnemyShotProbe.get(game,"nKillEnemies")+","+OriginalEnemyShotProbe.get(game,"NowPlayerPoint"));
        }
        SBone bank=bones();int[] acts={600,602,603,604,605,614,610,606,611,607,612,613,608,609,614,601};int[] radii={300,600,700,700,600};
        for(int pose=0;pose<16;pose++)for(int frame:new int[]{0,bank.BoneInfo[pose].BonePos[0].length/2,bank.BoneInfo[pose].BonePos[0].length-1})for(int yaw:new int[]{0,90,180,-90,64})for(int point=-1;point<5;point++)for(float edge:new float[]{-.25f,0,.25f})for(int mounted=0;mounted<2;mounted++){
            GameMain game=fixture(memory,0,yaw);Manager manager=(Manager)OriginalEnemyShotProbe.get(game,"m3d");manager.MgrBone=new SBone[17];manager.MgrBone[16]=bank;
            SEnemyElem q=queen(game);q.actCode=acts[pose];q.animCode=pose;q.EnanimFrame=frame;q.pos.set(0,pose==6||pose==8?-100:pose==0||pose==7||pose==9||pose==10||pose==11?0:100,0);q.power_1=137;q.power_2=73;q.isIgnoreBullet=pose==15;
            ESVector center=new ESVector();if(point>=0){Transform rotation=new Transform();rotation.rotate(0,1,0,yaw);manager.transform(center,rotation,bank.BoneInfo[pose].BonePos[point][frame]);}manager.addVec(center,center,q.pos);
            ESVector player=new ESVector(center.v[0]+(point<0?500:radii[point])+edge,center.v[1],center.v[2]);OriginalEnemyShotProbe.set(game,"playerPos",player);OriginalEnemyShotProbe.set(game,"playerLife",1000);OriginalEnemyShotProbe.set(game,"isPlayerRideVital",mounted==1);
            SVitalElem suit=new SVitalElem();suit.life=4000;OriginalEnemyShotProbe.set(game,"pRideVital",suit);
            game.CollisionEnemiesAndPlayer();
            System.out.println("queenContact,"+pose+","+frame+","+yaw+","+mounted+","+player.v[0]+","+player.v[1]+","+(-player.v[2])+","+OriginalEnemyShotProbe.get(game,"playerLife")+","+suit.life+","+OriginalEnemyShotProbe.get(game,"playerDum"));
        }
    }
}
