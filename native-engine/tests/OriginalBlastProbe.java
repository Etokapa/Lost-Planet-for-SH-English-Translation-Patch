import java.lang.reflect.*;
import java.util.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;
import com.docomostar.ui.util3d.Vector3D;

// Untouched enemy branches of BombCollisionCommon/2. Player damage is disabled;
// each independent case starts with the original 800 radius, not a previous
// call's mutable global radius. Matrices use the documented quarter-turn and
// zero-root translation adapter. No original damage decision is reconstructed.
public final class OriginalBlastProbe {
    static ESVector rotated(ESVector point,int yaw,ESVector position){
        int q=Math.floorMod(yaw/90,4),c=new int[]{1,0,-1,0}[q],s=new int[]{0,1,0,-1}[q];
        return new ESVector(position.v[0]+c*point.v[0]+s*point.v[2],position.v[1]+point.v[1],position.v[2]-s*point.v[0]+c*point.v[2]);
    }
    public static void main(String[] args)throws Exception {
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Method ordinary=GameMain.class.getDeclaredMethod("BombCollisionCommon",ESVector.class,int.class,int.class);ordinary.setAccessible(true);
        Method charged=GameMain.class.getDeclaredMethod("BombCollisionCommon2",ESVector.class,int.class,SBulletElem.class);charged.setAccessible(true);
        _Bone queen=OriginalBulletProbe.queen(args[0]),spider=OriginalBulletProbe.bone(args[0],"ak_spider_bone.jar","ak_spider_default.bin");int count=0;
        for(int type:new int[]{10,11,12,14,15,20,22,23,31})for(int yaw:new int[]{0,90,180,270})for(int method=0;method<2;method++){
            ESVector position=new ESVector(137,600,-299);List<ESVector> centers=new ArrayList<>();centers.add(position);
            if(type==20){centers.add(new ESVector(137,-165,-299));centers.add(new ESVector(137,-298,-299));centers.add(rotated(new ESVector(0,895,105),yaw,position));
                for(ESVector[] track:queen.BonePos)centers.add(rotated(track[0],yaw,position));}
            for(ESVector center:centers)for(int axis=0;axis<3;axis++)for(int sign:new int[]{-1,1})for(int distance:new int[]{799,800,801}){
                GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
                for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){
                    field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());
                    if(field.getType()==Transform.class)field.set(game,new Transform());
                    if(field.getType()==Vector3D.class)field.set(game,new Vector3D());
                }
                Mgr3d manager=(Mgr3d)memory.allocateInstance(Mgr3d.class);
                for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==ESVector.class){field.setAccessible(true);field.set(manager,new ESVector());}
                manager.MgrBone=new SBone[17];manager.MgrBone[1]=new SBone(null);manager.MgrBone[1].BoneInfo=new _Bone[]{spider};
                manager.MgrBone[16]=new SBone(null);manager.MgrBone[16].BoneInfo=new _Bone[]{queen};OriginalBulletProbe.set(game,"m3d",manager);
                SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();
                SEnemyElem enemy=enemies[0];enemy.type=type;enemy.isEnable=true;enemy.defence=250;enemy.pos.set(position);enemy.ang.v[1]=yaw;
                OriginalBulletProbe.set(game,"enemyElems",enemies);OriginalBulletProbe.set(game,"isPlayerIgnoreDamage",true);
                OriginalBulletProbe.set(game,"damagedFromGrenadeThisFrame",-123);ESVector origin=new ESVector(center);origin.v[axis]+=sign*distance;
                SGrenadeElem.GRENADE_BOMB_COL_RADIUS=800;int power=method==0?2300:2400;
                if(method==0)ordinary.invoke(game,origin,power,0);
                else{SBulletElem bullet=new SBulletElem();bullet.type=3;bullet.ownerCode=0;charged.invoke(game,origin,power,bullet);}
                if((Integer)OriginalBulletProbe.get(game,"damagedFromGrenadeThisFrame")!=0)throw new AssertionError("Original blast routine did not finish its enemy loop");
                System.out.println("{\"type\":"+type+",\"yaw\":"+yaw+",\"position\":"+OriginalBulletProbe.vec(position)+",\"origin\":"+OriginalBulletProbe.vec(origin)+",\"method\":"+method+",\"power\":"+power+",\"hit\":"+enemy.isHit+",\"damage\":"+enemy.subLifeAtHit+"}");count++;
            }
        }
        if(count!=2448)throw new AssertionError("Unexpected authored Queen region count: "+count);
        System.err.println("Original grenade/charged-blast enemy decisions: "+count);
    }
}
