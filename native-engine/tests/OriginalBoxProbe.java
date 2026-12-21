import java.lang.reflect.*;
import java.util.*;
import sun.misc.Unsafe;

// Build-only oracle: call original Mgr3d.GetCollision, never reconstruct its
// expected answers, create graphics, or modify the game package.
public final class OriginalBoxProbe {
    public static void main(String[] args)throws Exception {
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Mgr3d manager=(Mgr3d)memory.allocateInstance(Mgr3d.class);
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){
            field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());
            if(field.getName().equals("TempVector")){ESVector[][] faces=new ESVector[12][3];for(int i=0;i<12;i++)for(int j=0;j<3;j++)faces[i][j]=new ESVector();field.set(manager,faces);}
        }
        Random random=new Random(0x42584c50);int count=0;
        System.out.println("cx,cy,cz,hx,hy,hz,ax,ay,az,bx,by,bz,hit,x,y,z");
        for(int[] extent:new int[][]{{200,200,200},{300,200,300},{70,150,70},{150,400,150}}){
            ESVector center=new ESVector(137,150,-299);
            for(int axis=0;axis<3;axis++)for(int offset:new int[]{-1,0,1})for(int start:new int[]{-1000,0,1000})for(int end:new int[]{-1000,0,1000}){
                ESVector a=new ESVector(center.v[0],center.v[1],center.v[2]),b=new ESVector(center.v[0],center.v[1],center.v[2]);
                a.v[axis]+=start;b.v[axis]+=end;a.v[(axis+1)%3]+=extent[(axis+1)%3]+offset;b.v[(axis+1)%3]=a.v[(axis+1)%3];
                sample(manager,center,extent,a,b);count++;
            }
            for(int i=0;i<1500;i++){
                ESVector a=new ESVector(random.nextInt(2001)-1000+center.v[0],random.nextInt(2001)-1000+center.v[1],random.nextInt(2001)-1000+center.v[2]);
                ESVector b=new ESVector(random.nextInt(2001)-1000+center.v[0],random.nextInt(2001)-1000+center.v[1],random.nextInt(2001)-1000+center.v[2]);
                if(i%2!=0){a.v[0]+=.25f;a.v[1]-=.5f;a.v[2]+=.75f;b.v[0]-=.75f;b.v[1]+=.25f;b.v[2]-=.5f;}
                sample(manager,center,extent,a,b);count++;
            }
        }
        System.err.println("Original box intersections: "+count);
    }
    static void sample(Mgr3d manager,ESVector center,int[] half,ESVector a,ESVector b){
        ESVector result=new ESVector();boolean hit=manager.GetCollision(center,a,b,result,half[0],half[1],half[2]);
        System.out.println(center.v[0]+","+center.v[1]+","+center.v[2]+","+half[0]+","+half[1]+","+half[2]+","+a.v[0]+","+a.v[1]+","+a.v[2]+","+b.v[0]+","+b.v[1]+","+b.v[2]+","+(hit?1:0)+","+result.v[0]+","+result.v[1]+","+result.v[2]);
    }
}
