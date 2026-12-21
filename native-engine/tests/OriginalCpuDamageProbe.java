import java.lang.reflect.*;
import sun.misc.Unsafe;

// Build-only oracle: execute the untouched enemy damage boundary, never the renderer.
public final class OriginalCpuDamageProbe {
    public static void main(String[] args)throws Exception {
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);
        OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method damage=GameMain.class.getDeclaredMethod("DriveEnemyForCollisionCommon");damage.setAccessible(true);
        AppGB.DBG_enemy_Invincibility=false;
        for(int type:new int[]{30,10})for(int life:type==30?new int[]{0,1,1000}:new int[]{1000})
            for(int amount:type==30?new int[]{0,1,1000,100000}:new int[]{1,999})for(boolean vehicle:new boolean[]{false,true}) {
                GameMain game=OriginalSwapProbe.game();SEnemyElem[] enemies=new SEnemyElem[28];
                for(int i=0;i<enemies.length;i++){enemies[i]=new SEnemyElem();enemies[i].isEnable=false;}
                SEnemyElem enemy=enemies[0];enemy.isEnable=true;enemy.type=type;enemy.life=life;
                enemy.isHit=true;enemy.isVitHit=vehicle;enemy.subLifeAtHit=amount;
                ESVector[] vectors=new ESVector[5];for(int i=0;i<5;i++)vectors[i]=new ESVector();
                OriginalSwapProbe.set(game,"enemyElems",enemies);OriginalSwapProbe.set(game,"ForCollisionCommonVec",vectors);
                damage.invoke(game);
                System.out.println("damage,"+type+","+life+","+amount+","+(vehicle?1:0)+","+enemy.life+","+(enemy.isDum?1:0)+","+(enemy.isVitHit?1:0)+","+OriginalSwapProbe.get(game,"nKillEnemies"));
            }
    }
}
