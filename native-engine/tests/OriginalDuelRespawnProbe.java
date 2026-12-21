import java.lang.reflect.*;
import com.docomostar.ui.util3d.Transform;
import sun.misc.Unsafe;

// Build-only untouched death/respawn state, animation and resource chronology.
// Supplied damage and stationary input; no collision/world/P2P acceptance.
public final class OriginalDuelRespawnProbe {
    static final class Manager extends Mgr3d {Manager(){super(0,0,null,null,null,null);}}
    static int value(GameMain game,String name)throws Exception{return (Integer)OriginalSwapProbe.get(game,name);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        Method move=GameMain.class.getDeclaredMethod("MoveMan3"),advance=GameMain.class.getDeclaredMethod("ProcPlayerState"),pose=GameMain.class.getDeclaredMethod("DriveDummyManPause3"),heat=GameMain.class.getDeclaredMethod("UseHeat");
        move.setAccessible(true);advance.setAccessible(true);pose.setAccessible(true);heat.setAccessible(true);
        for(int mode:new int[]{2,3})for(int scenario=0;scenario<3;scenario++){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(Manager.class));OriginalSwapProbe.set(game,"CamMtx",new Transform());
            SPlayerWeapon[] weapons={new SPlayerWeapon(),new SPlayerWeapon(),new SPlayerWeapon()};
            weapons[0].type=0;weapons[0].nRestBullets=new int[]{73,0,600}[scenario];weapons[0].nRestFillingBullets=new int[]{7,0,20}[scenario];weapons[0].isEnable=true;
            weapons[1].type=1;weapons[1].nRestBullets=11;weapons[1].nRestFillingBullets=1;weapons[1].isEnable=true;
            weapons[2].type=4;weapons[2].nRestBullets=scenario+1;weapons[2].isEnable=true;
            OriginalSwapProbe.set(game,"playerWeapons",weapons);OriginalSwapProbe.set(game,"playerCurWeaponIdx",scenario%2);OriginalSwapProbe.set(game,"GmGameMode",mode);OriginalSwapProbe.set(game,"playerHeat",new int[]{123450,0,2000000}[scenario]);
            ((ESVector)OriginalSwapProbe.get(game,"playerPos")).set(137,0,299);((ESVector)OriginalSwapProbe.get(game,"masterInitPos")).set(0,0,-900);OriginalSwapProbe.set(game,"masterInitAngY",scenario*90);
            OriginalSwapProbe.set(game,"TempOnlinePoint1",730);
            for(int frame=0;frame<100;frame++){
                if(frame==0||frame==(scenario==2?25:55)){OriginalSwapProbe.set(game,"playerLife",0);OriginalSwapProbe.set(game,"playerState",60);OriginalSwapProbe.set(game,"playerStateContinueFrame",0);OriginalSwapProbe.set(game,"playerStateRestFrame",19);}
                move.invoke(game);heat.invoke(game);pose.invoke(game);
                ESVector position=(ESVector)OriginalSwapProbe.get(game,"playerPos");
                System.out.println("respawn,"+mode+","+scenario+","+frame+","+value(game,"playerState")+","+value(game,"playerStateContinueFrame")+","+value(game,"playerLife")+","+value(game,"playerHeat")+","+position.v[0]+","+position.v[1]+","+position.v[2]+","+value(game,"playerAnimCode")+","+value(game,"playerAnimFrame")+","+weapons[0].nRestBullets+","+weapons[0].nRestFillingBullets+","+weapons[1].nRestBullets+","+weapons[1].nRestFillingBullets+","+weapons[2].nRestBullets+","+value(game,"playerCurWeaponIdx")+","+value(game,"Combo")+","+value(game,"ComboPoint")+","+value(game,"TempOnlinePoint1")+","+((Boolean)OriginalSwapProbe.get(game,"isPlayerIgnoreDamage")?1:0));
                advance.invoke(game);
            }
        }
    }
}
