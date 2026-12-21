import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Untouched DCyclopsShotCommon, with firing disabled so AddBullet/render/audio
// are not entered. Observe both original ground-query segments and RNG draw.
// Also invoke untouched DCyclopsDead2 with explicit live quarter-turn poses,
// recording the actual SSnowSplash pool. Object setters/ground are adapters;
// the original effect request routine and Mgr3d.transform remain untouched.
public final class OriginalCyclopsShotProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        int queries;ESVector from=new ESVector(),to=new ESVector();
        @Override public float Atan2(ESVector a,ESVector b){return 0;}
        @Override public void transform(ESVector out,Transform matrix,ESVector in){
            // Cyclops rotates only (0,10,0): yaw cannot change that vector.
            if(in.v[0]!=0||in.v[1]!=10||in.v[2]!=0)throw new AssertionError("Nonvertical shot origin");out.set(in);
        }
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(queries>0)for(int i=0;i<3;i++)if(a.v[i]!=from.v[i]||b.v[i]!=to.v[i])throw new AssertionError("Ground query changed segment");
            from.set(a);to.set(b);queries++;return false;
        }
    }
    static final class Random extends GRandom {
        int index,calls;
        @Override public int RunInt(int bound){if(bound!=9)throw new AssertionError("Wrong history bound");calls++;return index;}
    }
    static final class EffectManager extends Mgr3d {
        EffectManager(){super(0,0,null,null,null,null);}
        @Override public boolean GetElev(ESVector point,int height){return false;}
        @Override public void SetObjPos(int index,ESVector value){}
        @Override public void SetObjAng(int index,ESVector value){}
        @Override public void SetObjMotion(int index,int value){}
        @Override public void SetObjAnimFrame(int index,int value){}
    }
    static final class EffectRandom extends GRandom {
        int choice,calls;
        @Override public int RunInt(int bound){if(bound!=10)throw new AssertionError("Wrong down-effect RNG bound");calls++;return choice;}
    }
    static void set(GameMain game,String name,Object value)throws Exception{Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);f.set(game,value);}
    static String vector(ESVector value){return value.v[0]+","+value.v[1]+","+(-value.v[2]);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Method shot=GameMain.class.getDeclaredMethod("DCyclopsShotCommon",SEnemyElem.class,boolean[].class);shot.setAccessible(true);
        for(int index=0;index<9;index++)for(int height:new int[]{0,500})for(int offset:new int[]{0,75}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field f:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(f.getModifiers())){
                f.setAccessible(true);if(f.getType()==ESVector.class)f.set(game,new ESVector());if(f.getType()==Transform.class)f.set(game,new Transform());}
            Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.from=new ESVector();manager.to=new ESVector();
            Random random=new Random();random.index=index;set(game,"m3d",manager);set(game,"Ran",random);
            ESVector[] history=new ESVector[10];for(int i=0;i<10;i++)history[i]=new ESVector(1000+i*25,height+i*7,2000-i*31);set(game,"player10PrevPos",history);
            SEnemyElem enemy=new SEnemyElem();enemy.pos.set(offset,200+offset,offset*2);enemy.CyWeapon=new SPlayerWeapon();enemy.CyWeapon.isEnableShot=false;
            boolean[] fired={true};shot.invoke(game,enemy,fired);
            if(fired[0]||manager.queries!=2||random.calls!=1)throw new AssertionError("Original cooling-shot query/RNG path changed");
            System.out.println("cyclopsAim,"+index+","+height+","+offset+","+vector(manager.from)+","+vector(manager.to));
        }
        Mgr3d boxes=(Mgr3d)memory.allocateInstance(Mgr3d.class);
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){
            field.setAccessible(true);if(field.getType()==ESVector.class)field.set(boxes,new ESVector());
            if(field.getName().equals("TempVector")){ESVector[][] faces=new ESVector[12][3];for(int i=0;i<12;i++)for(int j=0;j<3;j++)faces[i][j]=new ESVector();field.set(boxes,faces);}
        }
        for(int suit=0;suit<2;suit++)for(int axis:new int[]{0,2})for(int direction:new int[]{-1,1})for(int end:new int[]{0,1000})for(int height:new int[]{-51,-50,0,50,120,150,200,350,400,401}){
            ESVector feet=new ESVector(137,20,299),center=new ESVector(137,20+(suit==1?200:150),299);
            ESVector from=new ESVector(137,20+height,299),to=new ESVector(137,20+height,299),result=new ESVector();
            from.v[axis]-=1000*direction;to.v[axis]+=end*direction;
            boolean hit=boxes.GetCollision(center,from,to,result,suit==1?300:200,200,suit==1?300:200);
            System.out.println("playerBox,"+suit+","+vector(feet)+","+vector(from)+","+vector(to)+","+(hit?1:0)+","+vector(result));
        }
        for(int targetHeight:new int[]{20,150}){
            ESVector feet=new ESVector(),center=new ESVector(0,150,0);double dy=targetHeight-310,length=Math.sqrt(1500.*1500+dy*dy);
            double stepY=dy*4000/length/30,stepZ=-1500.*4000/length/30;int hits=0;
            for(int tick=0;tick<20;tick++){
                ESVector from=new ESVector(0,(float)(310+stepY*tick),(float)(1500+stepZ*tick));
                ESVector to=new ESVector(0,(float)(310+stepY*(tick+1)),(float)(1500+stepZ*(tick+1))),result=new ESVector();
                boolean hit=boxes.GetCollision(center,from,to,result,200,200,200);if(hit)hits++;
                System.out.println("playerBox,0,"+vector(feet)+","+vector(from)+","+vector(to)+","+(hit?1:0)+","+vector(result));
            }
            System.out.println("flightSummary,"+targetHeight+","+hits);
        }
        Method down=GameMain.class.getDeclaredMethod("DCyclopsDead2",SEnemyElem.class);down.setAccessible(true);
        for(int yaw:new int[]{0,90,180,270})for(int frame:new int[]{0,1,10})for(int choice:new int[]{0,2,4,6,9}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){
                field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            set(game,"m3d",memory.allocateInstance(EffectManager.class));EffectRandom random=new EffectRandom();random.choice=choice;set(game,"Ran",random);
            SSnowSplashElem[] effects=new SSnowSplashElem[20];for(int i=0;i<effects.length;i++)effects[i]=new SSnowSplashElem();set(game,"snowSplashElems",effects);
            SEnemyElem enemy=new SEnemyElem();enemy.type=23;enemy.pos.set(137,200,299);enemy.ang.set(0,yaw,0);enemy.nSerialFrames=frame;
            down.invoke(game,enemy);if(random.calls!=1)throw new AssertionError("Down effect RNG cadence changed");
            int count=0;for(SSnowSplashElem effect:effects)if(effect.isEnable)count++;
            String row="cyclopsDown,"+yaw+","+frame+","+choice+","+count;
            for(SSnowSplashElem effect:effects)if(effect.isEnable)row+=","+effect.type+","+vector(effect.pos);
            System.out.println(row);
        }
    }
}
