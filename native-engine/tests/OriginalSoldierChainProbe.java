import java.lang.reflect.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;

// Serial original order -> request execution -> action dispatch. Supplied flat
// terrain and a full bullet pool isolate AI/action transitions, not combat.
public final class OriginalSoldierChainProbe {
    static final class Ground extends OriginalEnemyShotProbe.DeathManager {
        @Override public boolean GetElev(ESVector p,int ceiling){p.v[1]=0;return true;}
        @Override public boolean GetElev(ESVector p,float x,float y,float z,int ceiling){p.v[1]=0;return true;}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionVisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return false;}
    }
    static String vector(ESVector p){return "["+p.v[0]+","+p.v[1]+","+(-p.v[2])+"]";}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);Unsafe memory=(Unsafe)access.get(null);
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon"),drive=GameMain.class.getDeclaredMethod("DriveEnemy");order.setAccessible(true);drive.setAccessible(true);
        Transform.desktopMath=true;
        for(int squad:new int[]{1,3,4})for(int movement:new int[]{0,11}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            Ground manager=(Ground)memory.allocateInstance(Ground.class);OriginalEnemyShotProbe.mathFields(memory,manager,game);OriginalEnemyShotProbe.set(game,"m3d",manager);
            OriginalEnemyShotProbe.set(game,"WallDis",20000);OriginalEnemyShotProbe.set(game,"playerFootDownLevel",0);
            GRandom random=new GRandom();Field generator=GRandom.class.getDeclaredField("Ran");generator.setAccessible(true);generator.set(random,new java.util.Random(17));OriginalEnemyShotProbe.set(game,"Ran",random);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++){enemies[i]=new SEnemyElem();enemies[i].idx=i;}
            for(int i=0;i<squad;i++){SEnemyElem e=enemies[i];e.type=15;e.isEnable=true;e.moveType=movement;e.pos.set(i*100,0,0);e.life=e.maxLife=1000;e.nevec_weapon.type=i%4;e.nevec_weapon.isEnableShot=true;}
            OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            SBulletElem[] bullets=new SBulletElem[20];for(int i=0;i<20;i++){bullets[i]=new SBulletElem();bullets[i].isEnable=true;}OriginalEnemyShotProbe.set(game,"bulletElems",bullets);
            SWeaponData[] weapons=new SWeaponData[5];for(int i=0;i<5;i++)weapons[i]=new SWeaponData();OriginalEnemyShotProbe.set(game,"weaponDatas",weapons);
            SPlayerWeapon[] carried=new SPlayerWeapon[3];for(int i=0;i<3;i++)carried[i]=new SPlayerWeapon();OriginalEnemyShotProbe.set(game,"playerWeapons",carried);OriginalEnemyShotProbe.set(game,"sceneCode",310);
            OriginalEnemyShotProbe.set(game,"grenadeElems",new SGrenadeElem[]{new SGrenadeElem()});
            ESVector[] history=new ESVector[10];for(int i=0;i<10;i++)history[i]=new ESVector();OriginalEnemyShotProbe.set(game,"player10PrevPos",history);
            for(int frame=0;frame<120;frame++){
                ESVector player=frame<50?new ESVector(1000,0,1800):frame<80?new ESVector(5000,0,0):new ESVector(300,0,1200);
                OriginalEnemyShotProbe.set(game,"playerPos",player);OriginalEnemyShotProbe.set(game,"playerPrevPos",player);OriginalEnemyShotProbe.set(game,"gameFrame",frame);
                for(ESVector p:history)p.set(player);if(frame==20)for(int i=0;i<squad;i++)enemies[i].nevec_isReqHitFound=true;
                order.invoke(game);drive.invoke(game);
                StringBuilder states=new StringBuilder();int shots=0;
                for(int i=0;i<squad;i++){SEnemyElem e=enemies[i];if(e.nSerialFrames==0)throw new AssertionError("Original action dispatch did not execute");if(i>0)states.append(',');
                    if(e.nevec_weapon.nFramesAfterLastShot==0&&e.nevec_weapon.isEnableMuzzleFlush==1)++shots;
                    states.append("{\"position\":"+vector(e.pos)+",\"action\":"+e.actCode+",\"frame\":"+e.nSerialFrames+",\"active\":"+e.isActNow+",\"found\":"+e.nevec_isFoundNow+",\"hit\":"+e.nevec_isReqHitFound+",\"yaw\":"+e.ang.v[1]+",\"draw\":"+e.DrawAng.v[1]+",\"pose\":"+e.animCode+",\"poseFrame\":"+e.EnanimFrame+",\"walk\":"+e.nevec_moveContinueCount+",\"moving\":"+e.nevec_move+",\"look\":"+e.LookAroundCnt+"}");}
                // Scene 310 has no Drive/Draw work; its original GameProc tail
                // advances weapon readiness after the real AI/action dispatch.
                game.GameProc(false);
                System.out.println("{\"squad\":"+squad+",\"movement\":"+movement+",\"frame\":"+frame+",\"shots\":"+shots+",\"player\":"+vector(player)+",\"enemies\":["+states+"]}");
            }
        }
        Method damage=GameMain.class.getDeclaredMethod("DriveEnemyForCollisionCommon");damage.setAccessible(true);
        for(int life:new int[]{100,1000})for(int amount:new int[]{0,1,200,1000}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);if(field.getType()==ESVector.class)field.set(game,new ESVector());if(field.getType()==Transform.class)field.set(game,new Transform());}
            Ground manager=(Ground)memory.allocateInstance(Ground.class);OriginalEnemyShotProbe.mathFields(memory,manager,game);OriginalEnemyShotProbe.set(game,"m3d",manager);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            SEnemyElem enemy=enemies[0];enemy.type=15;enemy.isEnable=enemy.isActNow=enemy.isHit=true;enemy.life=enemy.maxLife=life;enemy.keepHeat=40000;enemy.actCode=710;enemy.nSerialFrames=3;enemy.subLifeAtHit=amount;
            ESVector[] scratch=new ESVector[5];for(int i=0;i<5;i++)scratch[i]=new ESVector();OriginalEnemyShotProbe.set(game,"ForCollisionCommonVec",scratch);
            SHeatElem[] heat=new SHeatElem[30];for(int i=0;i<30;i++)heat[i]=new SHeatElem();OriginalEnemyShotProbe.set(game,"heatElems",heat);
            OriginalEnemyShotProbe.set(game,"HeatScl",new ESVector[]{new ESVector(50,50,0),new ESVector(150,70,0)});
            damage.invoke(game);int drops=0;for(SHeatElem h:heat)if(h.isEnable)drops++;
            StringBuilder death=new StringBuilder();
            if(enemy.isReqAct&&enemy.reqActCode==701)for(int frame=0;frame<19;frame++){
                drive.invoke(game);if(frame>0)death.append(',');death.append("{\"enabled\":"+enemy.isEnable+",\"frozen\":"+enemy.isFreeze+",\"pose\":"+enemy.animCode+",\"poseFrame\":"+enemy.EnanimFrame+"}");}
            System.out.println("damage,{\"life\":"+life+",\"amount\":"+amount+",\"health\":"+enemy.life+",\"action\":"+enemy.actCode+",\"kills\":"+OriginalEnemyShotProbe.get(game,"nKillEnemies")+",\"score\":"+OriginalEnemyShotProbe.get(game,"NowPlayerPoint")+",\"drops\":"+drops+",\"heat\":"+(drops==0?0:heat[0].heatValue)+",\"hit\":"+enemy.isDum+",\"death\":["+death+"]}");
        }
    }
}
