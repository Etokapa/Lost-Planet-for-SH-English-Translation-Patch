import java.lang.reflect.*;
import java.util.concurrent.atomic.AtomicLong;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Untouched order/request/execute methods and GRandom, with observed seeded
// java.util.Random state. One enabled actor isolates its decision dispatch;
// Additional mixed groups exercise the real whole order pass followed by
// individual shot methods. No proprietary device rendering is invoked.
public final class OriginalSuitOrderProbe {
    static final class TraceRandom extends java.util.Random {
        int six,hundred,nine,lastNine;
        TraceRandom(long seed){super(seed);}
        @Override public int nextInt(int bound){if(bound==6)six++;else if(bound==100)hundred++;else if(bound==9)nine++;else throw new AssertionError("Unexpected RNG bound "+bound);int value=super.nextInt(bound);if(bound==9)lastNine=value;return value;}
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        long seedOffset=memory.objectFieldOffset(java.util.Random.class.getDeclaredField("seed"));
        Field wrapped=GRandom.class.getDeclaredField("Ran");wrapped.setAccessible(true);
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);
        Method execute=GameMain.class.getDeclaredMethod("ExecReqAct",SEnemyElem.class);execute.setAccessible(true);
        Method shot=GameMain.class.getDeclaredMethod("DVitalShotCommon",SEnemyElem.class,boolean[].class);shot.setAccessible(true);
        for(int defined:new int[]{1,2,3,28})for(int layout=0;layout<4;layout++)for(int prior:new int[]{0,1100,1104})for(long seed:new long[]{0,1,2,5,11,42,63,123}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            OriginalEnemyShotProbe.set(game,"m3d",memory.allocateInstance(OriginalEnemyShotProbe.Manager.class));
            TraceRandom random=new TraceRandom(seed);GRandom wrapper=new GRandom();wrapped.set(wrapper,random);OriginalEnemyShotProbe.set(game,"Ran",wrapper);
            float rootX=layout==1||layout==2?1000:0,rootZ=layout==3?-1000:0;
            ESVector player=new ESVector(rootX,0,rootZ+2000);OriginalEnemyShotProbe.set(game,"playerPos",player);OriginalEnemyShotProbe.set(game,"playerPrevPos",new ESVector(rootX,0,rootZ+2000));
            OriginalEnemyShotProbe.set(game,"gameFrame",100);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<enemies.length;i++)enemies[i]=new SEnemyElem();
            for(int i=1;i<defined;i++){enemies[i].type=i%2==0?10:15;
                if(layout==0||layout==1&&i>=5)enemies[i].pos.set(30000+i*10,0,30000);
                else if(layout==1)enemies[i].pos.set(rootX+i*100,0,rootZ);
                else if(layout==2)enemies[i].pos.set(rootX+500,0,rootZ);
                else enemies[i].pos.set(499.99997f,0,rootZ+.171875f);}
            SEnemyElem enemy=enemies[0];enemy.idx=0;enemy.type=31;enemy.pos.set(rootX,0,rootZ);enemy.prevPos.set(enemy.pos);enemy.isEnable=true;enemy.nevec_isFoundNow=true;enemy.actCode=prior;enemy.nSerialFrames=7;
            enemy.bvital_weapons=new SPlayerWeapon[]{new SPlayerWeapon(),new SPlayerWeapon()};OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<bullets.length;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}OriginalEnemyShotProbe.set(game,"bulletElems",bullets);
            ESVector[] history=new ESVector[10];for(int i=0;i<history.length;i++)history[i]=new ESVector(rootX,0,rootZ+2000);OriginalEnemyShotProbe.set(game,"player10PrevPos",history);
            order.invoke(game);boolean requested=enemy.isReqAct,forced=enemy.isReqActForce;execute.invoke(game,enemy);
            if(enemy.actCode==1102||enemy.actCode==1103)shot.invoke(game,enemy,new boolean[1]);
            long state=((AtomicLong)memory.getObject(random,seedOffset)).get();
            System.out.println("suitOrder,"+defined+","+layout+","+prior+","+seed+","+(requested?1:0)+","+(forced?1:0)+","+enemy.actCode+","+enemy.nSerialFrames+","+state+","+random.six+","+random.hundred+","+random.nine);
        }
        for(float[] point:new float[][]{{0,0},{.5f,0},{499.99997f,.171875f},{500,0},{800.99994f,.25f},{1500.0001f,0},{1700,.5f},{100000,100000},{1000000,-1000000}})
            System.out.println("planarRange,"+point[0]+","+point[1]+","+Mgr3d.getDistance2D(new ESVector(),new ESVector(point[0],0,point[1])));
        mixedGroups(memory,seedOffset,wrapped,order,execute);
    }
    static void mixedGroups(Unsafe memory,long seedOffset,Field wrapped,Method order,Method execute)throws Exception{
        int[][] groups={{22,31,15},{31,15,22},{15,22,31},{15,15,15,31,22},{31,31,31,31},{22,22,22},{11,22,15},{22,11,31}};
        Method oldShot=GameMain.class.getDeclaredMethod("DVitalShotCommon",SEnemyElem.class,boolean[].class);oldShot.setAccessible(true);
        Method newShot=GameMain.class.getDeclaredMethod("DBandaroVitalShotCommon",SEnemyElem.class,boolean[].class);newShot.setAccessible(true);
        Method nevecShot=GameMain.class.getDeclaredMethod("DNevecShotCommon",SEnemyElem.class,boolean[].class,int.class);nevecShot.setAccessible(true);
        for(int group=0;group<groups.length;group++)for(int layout=0;layout<4;layout++)for(int firstActive=0;firstActive<2;firstActive++)for(long seed:new long[]{0,1,11,42}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            OriginalEnemyShotProbe.set(game,"m3d",memory.allocateInstance(OriginalEnemyShotProbe.Manager.class));
            TraceRandom random=new TraceRandom(seed);GRandom wrapper=new GRandom();wrapped.set(wrapper,random);OriginalEnemyShotProbe.set(game,"Ran",wrapper);
            OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(1000,0,2000));OriginalEnemyShotProbe.set(game,"playerPrevPos",new ESVector(1000,0,2000));OriginalEnemyShotProbe.set(game,"gameFrame",100);
            OriginalEnemyShotProbe.set(game,"grenadeElems",new SGrenadeElem[]{new SGrenadeElem()});
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<enemies.length;i++)enemies[i]=new SEnemyElem();
            for(int i=0;i<groups[group].length;i++){
                SEnemyElem enemy=enemies[i];enemy.idx=i;enemy.type=groups[group][i];enemy.moveType=11;enemy.isEnable=true;enemy.nevec_isFoundNow=true;enemy.MantisFlag=true;
                enemy.pos.set(1000+i*(layout==0?100:layout==1?500:layout==2?700:499.99997f),0,layout==2?i*250:0);enemy.prevPos.set(enemy.pos);
                enemy.bvital_weapons=new SPlayerWeapon[]{new SPlayerWeapon(),new SPlayerWeapon()};enemy.nevec_weapon=new SPlayerWeapon();
                if(i==0&&firstActive!=0){enemy.isActNow=true;enemy.actCode=enemy.type==22?903:enemy.type==31?1103:enemy.type==11?205:717;}
            }
            OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<bullets.length;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}OriginalEnemyShotProbe.set(game,"bulletElems",bullets);
            ESVector[] history=new ESVector[10];for(int i=0;i<history.length;i++)history[i]=new ESVector(1000+i,0,2000);OriginalEnemyShotProbe.set(game,"player10PrevPos",history);
            order.invoke(game);for(int i=0;i<groups[group].length;i++)execute.invoke(game,enemies[i]);
            StringBuilder state=new StringBuilder();
            for(int i=0;i<groups[group].length;i++){
                SEnemyElem enemy=enemies[i];int before=random.nine;
                if(enemy.type==31&&(enemy.actCode==1102||enemy.actCode==1103))oldShot.invoke(game,enemy,new boolean[1]);
                if(enemy.type==22&&(enemy.actCode==902||enemy.actCode==903))newShot.invoke(game,enemy,new boolean[1]);
                if(enemy.type==15&&(enemy.actCode==717||enemy.actCode==724||enemy.actCode==727||enemy.actCode==728))nevecShot.invoke(game,enemy,null,0);
                state.append(',').append(enemy.actCode).append(',').append(random.nine==before?-1:random.lastNine);
            }
            long rng=((AtomicLong)memory.getObject(random,seedOffset)).get();
            System.out.println("mixedOrders,"+group+","+layout+","+firstActive+","+seed+","+rng+state);
        }
    }
}
