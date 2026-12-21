import java.lang.reflect.*;
import sun.misc.Unsafe;

// Build-only untouched BombCollisionCommon/2 player branches. Enemy slots are
// disabled; positions/ownership/immunity are supplied, not projectile flight.
public final class OriginalPlayerBlastProbe {
    static final class Sound extends AppSndMgr {@Override public void PlaySE(int index){}}
    static int get(GameMain game,String name)throws Exception{return (Integer)OriginalSwapProbe.get(game,name);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method ordinary=GameMain.class.getDeclaredMethod("BombCollisionCommon",ESVector.class,int.class,int.class);
        Method bullet=GameMain.class.getDeclaredMethod("BombCollisionCommon2",ESVector.class,int.class,SBulletElem.class);ordinary.setAccessible(true);bullet.setAccessible(true);
        float[][] offsets={{0,0,0},{799,0,0},{800,0,0},{801,0,0},{-799,0,0},{-800,0,0},{-801,0,0},
            {0,799,0},{0,800,0},{0,-800,0},{0,0,799},{0,0,800},{0,0,-800},
            {499,0,0},{500,0,0},{501,0,0},{-500,0,0},{0,500,0},{0,-500,0},{0,0,500},{0,0,-500},
            {500,0,1},{500,0,-1},{-500,0,1},{-500,0,-1},{799.999f,0,.2f},{500.0001f,0,0},{0,0,800.0001f}};
        AppGB.DBG_Invincibility=false;int count=0,hits=0;
        for(int method=0;method<3;method++)for(int owner=0;owner<2;owner++)for(int mounted=0;mounted<2;mounted++)
          for(int life:new int[]{100,1000})for(float yaw:new float[]{0,89.75f,179.75f,-90})for(int gate=0;gate<3;gate++)for(float[] offset:offsets){
            GameMain game=OriginalSwapProbe.game();Mgr3d manager=(Mgr3d)OriginalSwapProbe.memory.allocateInstance(Mgr3d.class);OriginalSwapProbe.set(game,"m3d",manager);
            Field managerGame=Mgr3d.class.getDeclaredField("gm");managerGame.setAccessible(true);managerGame.set(manager,game);
            SceneMG scene=(SceneMG)OriginalSwapProbe.memory.allocateInstance(SceneMG.class);scene.SndMgr=(Sound)OriginalSwapProbe.memory.allocateInstance(Sound.class);OriginalSwapProbe.set(game,"smg",scene);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();OriginalSwapProbe.set(game,"enemyElems",enemies);
            OriginalSwapProbe.set(game,"playerState",mounted==1?1000:0);OriginalSwapProbe.set(game,"playerLife",mounted==1?731:life);
            OriginalSwapProbe.set(game,"isPlayerRideVital",mounted==1);OriginalSwapProbe.set(game,"isPlayerIgnoreDamage",gate==1);OriginalSwapProbe.set(game,"isPlayerHitThisFrame",gate==2?1:0);
            SVitalElem suit=new SVitalElem();suit.life=life;OriginalSwapProbe.set(game,"pRideVital",suit);
            ((ESVector)OriginalSwapProbe.get(game,"playerPos")).set(137,600,299);((ESVector)OriginalSwapProbe.get(game,"playerAng")).set(0,yaw,0);
            ESVector origin=new ESVector(137+offset[0],600+offset[1],299-offset[2]);SGrenadeElem.GRENADE_BOMB_COL_RADIUS=800;
            if(method==0)ordinary.invoke(game,origin,2300,owner);
            else{SBulletElem shot=new SBulletElem();shot.type=method==2?3:1;shot.ownerCode=owner;bullet.invoke(game,origin,method==2?2400:1450,shot);}
            int hp=get(game,"playerLife"),state=get(game,"playerState");if(state!=(mounted==1?1000:0))++hits;
            System.out.println("playerBlast,"+method+","+owner+","+mounted+","+life+","+yaw+","+gate+",137,600,-299,"+origin.v[0]+","+origin.v[1]+","+(-origin.v[2])+","+hp+","+suit.life+","+get(game,"playerDum")+","+state);++count;
        }
        if(count!=8064||hits==0)throw new AssertionError("Incomplete original player blast execution");
        System.err.println(count+" original player blast cases, "+hits+" accepted reactions");
    }
}
