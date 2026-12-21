import java.lang.reflect.*;
import java.util.*;
import sun.misc.Unsafe;

// Build-only calls to untouched AddAutoAimReqElem/FixAutoAimOrder. Initial slots
// are test inputs, not reconstructed expected results. No graphics or matrices.
public final class OriginalAimProbe {
    static void set(Object object,String name,Object value)throws Exception{Field f=object.getClass().getDeclaredField(name);f.setAccessible(true);f.set(object,value);}
    static Object get(Object object,String name)throws Exception{Field f=object.getClass().getDeclaredField(name);f.setAccessible(true);return f.get(object);}
    static String slots(GameMain game,SAimAutoElem[] slots)throws Exception{
        Object current=get(game,"pAimAutoElemCurrent");int selected=-1;StringBuilder result=new StringBuilder("{\"slots\":[");
        for(int i=0;i<10;i++){if(current==slots[i])selected=i;SAimAutoElem s=slots[i];if(i>0)result.append(',');
            result.append("{\"enabled\":").append(s.isEnable).append(",\"rounded\":").append(s.isRounded).append(",\"enemy\":").append(s.enemyIndex).append(",\"point\":").append(s.aimIndex)
                .append(",\"position\":[").append(s.posX).append(',').append(s.posY).append(',').append(s.posZ).append("],\"distance\":").append(s.distance).append('}');}
        return result.append("],\"current\":").append(selected).append('}').toString();
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);Random random=new Random(0x41494d);
        Method add=GameMain.class.getDeclaredMethod("AddAutoAimReqElem",int.class,int.class,ESVector.class);add.setAccessible(true);
        Method fix=GameMain.class.getDeclaredMethod("FixAutoAimOrder");fix.setAccessible(true);
        for(int sample=0;sample<1200;sample++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);SAimAutoElem[] active=new SAimAutoElem[10],requests=new SAimAutoElem[20];
            for(int i=0;i<10;i++){active[i]=new SAimAutoElem();active[i].isEnable=i<sample%11;active[i].isRounded=random.nextBoolean();active[i].enemyIndex=i;active[i].aimIndex=0;active[i].posX=i*77;active[i].posY=25;active[i].posZ=100;active[i].distance=i*88;}
            for(int i=0;i<20;i++)requests[i]=new SAimAutoElem();
            set(game,"aimAutoElems",active);set(game,"aimAutoReqElems",requests);set(game,"AutoTemp",new SAimAutoElem());set(game,"AutoTagTemp",new ESVector());
            ESVector camera=new ESVector(71.25f,200,-55.5f);set(game,"camPos",camera);
            if(sample%11>0&&sample%3!=0)set(game,"pAimAutoElemCurrent",active[random.nextInt(sample%11)]);
            String initial=slots(game,active);StringBuilder candidates=new StringBuilder("[");boolean comma=false;
            int count=new int[]{0,1,9,10,20,28}[sample%6];
            for(int i=0;i<count;i++){
                int enemy=(i+sample%5)%28;ESVector p=new ESVector((i%4)*100+.25f,(sample%7)*25+.5f,(random.nextInt(7)-3)*100+.75f);
                if(comma)candidates.append(',');comma=true;candidates.append("{\"enemy\":").append(enemy).append(",\"point\":0,\"position\":[").append(p.v[0]).append(',').append(p.v[1]).append(',').append(p.v[2]).append("]}");
                add.invoke(game,enemy,0,p);
            }
            candidates.append(']');fix.invoke(game);
            System.out.println("{\"initial\":"+initial+",\"camera\":[71.25,200,-55.5],\"candidates\":"+candidates+",\"expected\":"+slots(game,active)+"}");
        }
        System.err.println("Original auto-aim slot refreshes: 1200");
    }
}
