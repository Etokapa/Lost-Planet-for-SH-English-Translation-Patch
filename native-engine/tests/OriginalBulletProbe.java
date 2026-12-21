import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;
import java.io.*;
import java.util.zip.*;

// Execute untouched DriveBullet through ordinary damage-request assignment.
// Stage queries return no obstruction. GetCollision and transform are original.
// Explicit adapters replace only the quantized sphere predicate and SDK's no-op
// quarter-turn matrices/fixed conversion. This proves dispatch, not HitSp's
// numerical parity or arbitrary device transforms.
public final class OriginalBulletProbe {
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        ESVector hitOutput;
        @Override public boolean HitSp(float radius,ESVector center,ESVector from,ESVector to){
            double x=(double)from.v[0]-center.v[0],y=(double)from.v[1]-center.v[1],z=(double)from.v[2]-center.v[2];
            double dx=(double)to.v[0]-from.v[0],dy=(double)to.v[1]-from.v[1],dz=(double)to.v[2]-from.v[2];
            double a=dx*dx+dy*dy+dz*dz,b=x*dx+y*dy+z*dz,c=x*x+y*y+z*z-(double)radius*radius,t=0;
            if(c>0){if(a<1e-9)return false;double disc=b*b-a*c;if(disc<0)return false;t=(-b-Math.sqrt(disc))/a;if(t<0||t>1)return false;}
            hitOutput.set((float)(from.v[0]+dx*t),(float)(from.v[1]+dy*t),(float)(from.v[2]+dz*t));return true;
        }
        @Override public void GetBonePos(int type,int point,int action,int frame,ESVector out){
            // These return values are overwritten in the branch under test;
            // Queen's actual five points are read directly from MgrBone below.
            out.set(0,0,0);
        }
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean store){return false;}
        @Override public boolean CollisionVisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean store){return false;}
    }
    static void set(Object object,String name,Object value)throws Exception {Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);f.set(object,value);}
    static Object get(Object object,String name)throws Exception {Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);return f.get(object);}
    static String vec(ESVector v){return "["+v.v[0]+","+v.v[1]+","+(-v.v[2])+"]";}
    static _Bone queen(String path)throws Exception {
        return bone(path,"QueenBone.jar","ak_queen_mantis_j_kama_default.bin");
    }
    static _Bone bone(String path,String archive,String name)throws Exception {
        try(ZipFile jar=new ZipFile(path);ZipInputStream nested=new ZipInputStream(jar.getInputStream(jar.getEntry(archive)))){
            for(ZipEntry e;(e=nested.getNextEntry())!=null;)if(e.getName().equals(name)){
                DataInputStream in=new DataInputStream(nested);int count=in.readInt();_Bone bone=new _Bone(null);bone.BonePos=new ESVector[count][];
                for(int i=0;i<count;i++){int frames=in.readInt(),nameLength=in.readInt();in.skipNBytes(nameLength);bone.BonePos[i]=new ESVector[frames];
                    for(int f=0;f<frames;f++)bone.BonePos[i][f]=new ESVector(in.readShort(),in.readShort(),in.readShort());}
                return bone;
            }
        }throw new IOException("Original authored bank missing: "+archive+"!/"+name);
    }
    public static void main(String[] args)throws Exception {
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Method drive=GameMain.class.getDeclaredMethod("DriveBullet");drive.setAccessible(true);int count=0;_Bone queen=queen(args[0]);
        int[] types={10,11,12,14,15,20,22,23,31};
        for(int type:types)for(int yaw:new int[]{0,90,180,270})for(int direction:new int[]{-1,1})for(int height:new int[]{-201,-101,-100,-50,0,49,50,100,150,199,200,201,250,300,400,401,900,1500})for(int paired:new int[]{0,1}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){
                field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());
                if(field.getType()==Transform.class)field.set(game,new Transform());
            }
            Manager manager=(Manager)memory.allocateInstance(Manager.class);
            for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){
                field.setAccessible(true);if(field.getType()==ESVector.class)field.set(manager,new ESVector());
                if(field.getName().equals("TempVector")){ESVector[][] faces=new ESVector[12][3];for(int i=0;i<12;i++)for(int j=0;j<3;j++)faces[i][j]=new ESVector();field.set(manager,faces);}
            }
            set(game,"m3d",manager);manager.hitOutput=(ESVector)get(game,"HitVec");((ESVector)get(game,"playerAng")).v[1]=yaw;
            manager.MgrBone=new SBone[17];manager.MgrBone[16]=new SBone(null);manager.MgrBone[16].BoneInfo=new _Bone[]{queen};
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<20;i++)bullets[i]=new SBulletElem();
            bullets[0].isEnable=true;bullets[0].power=123;bullets[0].movePos.set(-1000*direction,height,0);bullets[0].moveVec.set(2000*direction,0,0);set(game,"bulletElems",bullets);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();
            enemies[0].isEnable=true;enemies[0].type=type;enemies[0].pos.set(0,0,0);enemies[0].ang.v[1]=yaw;
            if(paired!=0){enemies[1].isEnable=true;enemies[1].type=types[(java.util.Arrays.binarySearch(types,type)+1)%types.length];enemies[1].pos.set(100*direction,0,0);enemies[1].ang.v[1]=yaw;}
            set(game,"enemyElems",enemies);ESVector result=(ESVector)get(game,"nearestCrossPos");result.set(12345,23456,34567);
            ESVector from=new ESVector();from.set(bullets[0].movePos);drive.invoke(game);int selected=-1,damage=0;
            for(int i=0;i<28;i++)if(enemies[i].isHit){if(selected!=-1)throw new AssertionError("Multiple bullet targets");selected=i;damage=enemies[i].subLifeAtHit;}
            if((selected>=0)!=(result.v[0]!=12345))throw new AssertionError("Selection/damage request mismatch");
            System.out.println("{\"type\":"+type+",\"yaw\":"+yaw+",\"secondType\":"+(paired!=0?enemies[1].type:-1)+",\"secondPosition\":"+vec(enemies[1].pos)+",\"from\":"+vec(from)+",\"to\":["+(1000*direction)+","+height+",0],\"hit\":"+(selected>=0)+",\"selected\":"+selected+",\"damage\":"+damage+",\"position\":"+vec(result)+"}");count++;
            if((type==15||type==31||type==23)&&yaw==0&&direction==1&&height==100&&paired==0){
                for(int power:new int[]{0,1,123})for(int defence:new int[]{0,999,1000}){
                    SEnemyElem target=enemies[0];target.isHit=false;target.subLifeAtHit=0;target.nevec_isReqHitFound=false;target.defence=defence;
                    bullets[0]=new SBulletElem();
                    bullets[0].isEnable=true;bullets[0].power=power;bullets[0].movePos.set(-1000,100,0);bullets[0].moveVec.set(2000,0,0);
                    drive.invoke(game);
                    System.out.println("{\"kind\":\"defended-hit\",\"type\":"+type+",\"power\":"+power+",\"defence\":"+defence+",\"hit\":"+target.isHit+",\"damage\":"+target.subLifeAtHit+",\"alert\":"+target.nevec_isReqHitFound+"}");
                }
            }
        }
        System.err.println("Original bullet dispatches with continuous sphere adapter: "+count);
        Mgr3d raw=(Mgr3d)memory.allocateInstance(Mgr3d.class);
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==ESVector.class){field.setAccessible(true);field.set(raw,new ESVector());}
        boolean shortHit=raw.HitSp(250,new ESVector(),new ESVector(1000,0,0),new ESVector(1000,133,0));
        boolean fullHit=raw.HitSp(250,new ESVector(),new ESVector(1000,0,0),new ESVector(1000,399,0));
        if(!shortHit||fullHit)throw new AssertionError("Original quantized short-segment counterexample changed");
        System.out.println("{\"kind\":\"quantized-short-segment\",\"shortHit\":"+shortHit+",\"fullHit\":"+fullHit+"}");
    }
}
