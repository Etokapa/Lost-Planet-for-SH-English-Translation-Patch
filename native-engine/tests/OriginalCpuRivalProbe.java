import java.lang.reflect.*;
import sun.misc.Unsafe;

// Untouched original type-30 order selection. One dormant CPU slot, supplied
// camera distances and a non-rival render slot; no renderer or action dispatch.
public final class OriginalCpuRivalProbe {
    static class Choices extends GRandom {
        int choice,hundreds,purposes;
        @Override public int RunInt(int bound){if(bound==100){hundreds++;return choice;}if(bound==3){purposes++;return 2;}throw new AssertionError(bound);}
    }
    static void set(GameMain game,String name,Object value)throws Exception{Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);f.set(game,value);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon");order.setAccessible(true);
        GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
        for(Field f:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(f.getModifiers())&&f.getType()==ESVector.class){f.setAccessible(true);f.set(game,new ESVector());}
        SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++){enemies[i]=new SEnemyElem();enemies[i].idx=i;}
        SEnemyElem cpu=enemies[0];cpu.type=30;cpu.isEnable=true;set(game,"enemyElems",enemies);set(game,"GmGameMode",2);
        Mgr3d manager=(Mgr3d)memory.allocateInstance(Mgr3d.class);manager.Smgr=(SMgr3dMember)memory.allocateInstance(SMgr3dMember.class);
        manager.Smgr.objElems=new SObjElem[]{new SObjElem()};set(game,"m3d",manager);
        Choices random=new Choices();set(game,"Ran",random);
        for(int post:new int[]{-1,0})for(int grenade:new int[]{-1,0})for(int range:new int[]{0,1999,2000,2001})for(int tagged=0;tagged<2;tagged++)for(int choice=0;choice<100;choice++){
            cpu.isActNow=cpu.isReqAct=cpu.isReqActForce=false;cpu.actCode=cpu.reqActCode=0;
            cpu.Rival.NowPurpose=0;cpu.Rival.RivalPoTime=post;cpu.Rival.RivalGeTime=grenade;cpu.Rival.isTag[0]=tagged!=0;
            ((ESVector)get(game,"camPos")).set(range,0,0);random.choice=choice;random.hundreds=random.purposes=0;
            order.invoke(game);if(!cpu.isReqAct)throw new AssertionError("No CPU request");
            System.out.println("cpuOrder,"+choice+","+post+","+grenade+","+range+","+tagged+","+cpu.reqActCode+","+(cpu.Rival.isTag[0]?1:0)+","+cpu.Rival.RivalPoTime+","+cpu.Rival.RivalGeTime+","+random.hundreds+","+random.purposes);
        }
    }
    static Object get(GameMain game,String name)throws Exception{Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);return f.get(game);}
}
