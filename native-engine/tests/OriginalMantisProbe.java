import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Untouched mantis callbacks with supplied ground/wall/facing queries.
// No device, SDK matrix approximation, body-tilt or pixel-parity claim.
public final class OriginalMantisProbe {
    static final class Manager extends OriginalEnemyShotProbe.DeathManager {
        int mode;float bearing;
        @Override public float Atan2(ESVector a,ESVector b){return bearing;}
        @Override public void getAngFromDirection(ESVector out,ESVector direction){out.set();}
        @Override public void transform(ESVector out,Transform matrix,ESVector in){out.set(in);}
        @Override public boolean GetElev(ESVector p,int ceiling){if(mode==0||ceiling<75.75f)return false;p.v[1]=75.75f;return true;}
        @Override public boolean GetElev(ESVector p,float x,float y,float z,int ceiling){return GetElev(p,ceiling);}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){
            if(mode!=2||a.v[2]<=-40||b.v[2]>-40)return false;float t=(-40-a.v[2])/(b.v[2]-a.v[2]);p.set(a.v[0]+(b.v[0]-a.v[0])*t,a.v[1]+(b.v[1]-a.v[1])*t,-40);n.set(0,0,4096);return true;
        }
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    public static void main(String[] args)throws Exception{
        Field field=Unsafe.class.getDeclaredField("theUnsafe");field.setAccessible(true);Unsafe memory=(Unsafe)field.get(null);
        int[] actions={200,201,202,204,205,206,207,208,210,211,212};
        String[] names={"DMantisEnter","DMantisIdle","DMantisApproach","DMantisApproachDash","DMantisRightSweep","DMantisLeftSweep","DMantisRightAtkLength","DMantisLeftAtkLength","DMantisDamageLow","DMantisAtkRightBack","DMantisAtkLeftBack"};
        int[] durations={6,1,25,12,30,30,30,30,20,32,32};
        for(int action=0;action<actions.length;action++)for(int mode=0;mode<3;mode++)for(int frame=0;frame<durations[action];frame++){
            Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.mode=mode;
            GameMain game=OriginalSuitJumpProbe.game(memory,manager,0,0);
            OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(0,100,4000));
            SEnemyElem enemy=new SEnemyElem();enemy.type=11;enemy.idx=0;enemy.isActNow=enemy.isEnable=true;enemy.nSerialFrames=frame;enemy.pos.set(0,100,0);enemy.prevPos.set(enemy.pos);enemy.mantis_enterPos.set(0,mode==0?100:75.75f,0);
            Method method=GameMain.class.getDeclaredMethod(names[action],SEnemyElem.class);method.setAccessible(true);method.invoke(game,enemy);
            SSnowSplashElem[] effects=(SSnowSplashElem[])OriginalEnemyShotProbe.get(game,"snowSplashElems");int count=0;for(SSnowSplashElem effect:effects)if(effect.isEnable)count++;
            String row="mantisAction,"+actions[action]+","+mode+","+frame+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.EnemyUpLevel+","+enemy.animCode+","+enemy.EnanimFrame+","+(enemy.isActNow?1:0)+","+count;
            for(SSnowSplashElem effect:effects)if(effect.isEnable)row+=","+effect.pos.v[0]+","+effect.pos.v[1]+","+(-effect.pos.v[2]);
            System.out.println(row);
        }
        for(float facing:new float[]{-179.75f,0,179.75f})for(float bearing:new float[]{-179.75f,-11.2f,-11.19999f,0,11.19999f,11.2f,179.75f})for(int frame:new int[]{0,9,10}){
            Manager manager=(Manager)memory.allocateInstance(Manager.class);manager.bearing=bearing;
            GameMain game=OriginalSuitJumpProbe.game(memory,manager,0,0);OriginalEnemyShotProbe.set(game,"playerPos",new ESVector(0,100,2000));
            SEnemyElem enemy=new SEnemyElem();enemy.type=11;enemy.isActNow=enemy.isEnable=true;enemy.nSerialFrames=frame;enemy.pos.set(0,100,0);enemy.ang.set(0,facing,0);
            Method sweep=GameMain.class.getDeclaredMethod("DMantisRightSweep",SEnemyElem.class);sweep.setAccessible(true);sweep.invoke(game,enemy);
            System.out.println("mantisTurn,"+facing+","+bearing+","+frame+","+enemy.ang.v[1]);
        }
    }
}
