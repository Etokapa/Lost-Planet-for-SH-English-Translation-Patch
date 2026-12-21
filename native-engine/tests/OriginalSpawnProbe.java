import java.io.*;
import java.lang.reflect.*;
import java.util.HexFormat;
import sun.misc.Unsafe;

// Whole untouched LoadMissonData, with synthetic MDT records and supplied ELV
// triangles. No original game startup, renderer, audio or files are modified.
public final class OriginalSpawnProbe {
    public static void main(String[] args)throws Exception{OriginalSpiderProbe.main(args);run(OriginalSpiderProbe.memory);OriginalWormProbe.run(OriginalSpiderProbe.memory);OriginalQueenProbe.run(OriginalSpiderProbe.memory);}
    static void shorts(DataOutputStream out,int... values)throws IOException{for(int value:values)out.writeShort(value);}
    static void enemy(DataOutputStream out,int type,int height,int yaw,int parent,int enabled)throws IOException{
        shorts(out,type,500,20,37,53,71,0,40,11,enabled,1000,-1000,1000,0,0,5,0,parent,30,height,-40,yaw,10,10,0,0,0,0,0,0);
    }
    static byte[] mission(int type,int height,int yaw,int vehicleMode)throws IOException{
        ByteArrayOutputStream bytes=new ByteArrayOutputStream();DataOutputStream out=new DataOutputStream(bytes);
        out.writeInt(1280332885);out.writeInt(200);shorts(out,0,0,0,0,0,7);out.writeInt(0);out.writeInt(0);
        shorts(out,0,10000,0,0);for(int i=0;i<10;i++)out.writeShort(i==3?1:0);
        shorts(out,0,0,0,180,1000,1000,0,600,-1,0,0); // player position/resources/weapons/grenades
        shorts(out,0,vehicleMode==0?0:1); // pickups, suits
        if(vehicleMode!=0)shorts(out,0,4000,1000,vehicleMode==3?31:30,0,vehicleMode==2?700:-40,180,0,0);
        shorts(out,0,type==12?2:1); // stage objects, enemies
        enemy(out,type,height,yaw,-1,1);if(type==12)enemy(out,10,height,yaw,0,0);
        shorts(out,0,0);out.flush();return bytes.toByteArray();
    }
    static GameMain fixture(Unsafe memory,int pattern)throws Exception{
            GameMain game=OriginalSpiderProbe.game(0,new OriginalSuitOrderProbe.TraceRandom(2));
            OriginalSpiderProbe.Manager manager=(OriginalSpiderProbe.Manager)OriginalEnemyShotProbe.get(game,"m3d");manager.actualScalarGround=true;manager.surfaceGround=OriginalSpiderProbe.queryGround(pattern);
            Field member=Mgr3d.class.getDeclaredField("Smgr");member.setAccessible(true);member.set(manager,memory.allocateInstance(SMgr3dMember.class));
            OriginalEnemyShotProbe.set(game,"gmd",new SGameData());
            SPlayerWeapon[] weapons=new SPlayerWeapon[3];for(int i=0;i<3;i++)weapons[i]=new SPlayerWeapon();OriginalEnemyShotProbe.set(game,"playerWeapons",weapons);
            OriginalEnemyShotProbe.set(game,"TempObjFlag",new int[11]);OriginalEnemyShotProbe.set(game,"iTempObj",new int[11]);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++)enemies[i]=new SEnemyElem();OriginalEnemyShotProbe.set(game,"enemyElems",enemies);
            SVitalElem[] suits=new SVitalElem[3];for(int i=0;i<3;i++)suits[i]=new SVitalElem();OriginalEnemyShotProbe.set(game,"vitalElems",suits);
            SPlaceWeaponElem[] pickups=new SPlaceWeaponElem[12];for(int i=0;i<12;i++)pickups[i]=new SPlaceWeaponElem();OriginalEnemyShotProbe.set(game,"placeWeaponElems",pickups);
            SStageObjElem[] objects=new SStageObjElem[8];for(int i=0;i<8;i++)objects[i]=new SStageObjElem();OriginalEnemyShotProbe.set(game,"stageObjElems",objects);
            return game;
    }
    static byte[] placement(int height,int yaw,int objectType)throws IOException{
        ByteArrayOutputStream bytes=new ByteArrayOutputStream();DataOutputStream out=new DataOutputStream(bytes);
        out.writeInt(1280332885);out.writeInt(200);shorts(out,0,0,0,0,0,7);out.writeInt(0);out.writeInt(0);
        shorts(out,0,10000,0,0);for(int i=0;i<10;i++)out.writeShort(i==3?1:0);
        shorts(out,120,height,-240,yaw,1000,1000,0,600,-1,0,0);
        shorts(out,1,0,30,height,-40,123); // pickup count/type/position/ammo
        shorts(out,1,0,4000,1000,-20,height,50,yaw,0,0); // suit
        shorts(out,1,objectType,40,height,60,200,1,0,0); // object
        shorts(out,0,0,0);out.flush();return bytes.toByteArray();
    }
    static void run(Unsafe memory)throws Exception{
        Method load=GameMain.class.getDeclaredMethod("LoadMissonData",DataInputStream.class);load.setAccessible(true);
        for(int type:new int[]{10,11,12,13,14,15,20,22,23,31})for(int pattern:new int[]{0,1,2})for(int height:new int[]{-500,0,300})for(int yaw:new int[]{-90,180})for(int vehicleMode:type==15||type==31?new int[]{0,1,2,3}:new int[]{0}){
            GameMain game=fixture(memory,pattern);SEnemyElem[] enemies=(SEnemyElem[])OriginalEnemyShotProbe.get(game,"enemyElems");SVitalElem[] suits=(SVitalElem[])OriginalEnemyShotProbe.get(game,"vitalElems");
            byte[] bytes=mission(type,height,yaw,vehicleMode);DataInputStream stream=new DataInputStream(new ByteArrayInputStream(bytes));
            boolean accepted;
            try{accepted=(Boolean)load.invoke(game,stream);}catch(InvocationTargetException failure){throw new IllegalStateException("Original loader failed for type="+type+" pattern="+pattern+" height="+height+" yaw="+yaw,failure.getCause());}
            if(!accepted||stream.available()!=0)throw new AssertionError("Original mission loader did not consume/accept complete MDT");
            SEnemyElem enemy=enemies[0];
            System.out.println("enemyStartup,"+pattern+","+HexFormat.of().formatHex(bytes)+","+enemy.type+","+enemy.pos.v[0]+","+enemy.pos.v[1]+","+(-enemy.pos.v[2])+","+enemy.ang.v[0]+","+enemy.ang.v[1]+","+enemy.ang.v[2]+","+enemy.InitPos.v[0]+","+enemy.InitPos.v[1]+","+(-enemy.InitPos.v[2])+","+enemy.InitAng.v[0]+","+enemy.InitAng.v[1]+","+enemy.InitAng.v[2]+","+(vehicleMode==0?-1:suits[0].isEnable?1:0)+","+enemy.targetArea.v[0]+","+enemy.targetArea.v[1]+","+(-enemy.targetArea.v[2]));
        }
        for(int pattern:new int[]{0,1,2})for(int height:new int[]{-500,0,300})for(int yaw:new int[]{-90,180})for(int objectType:new int[]{1,3,4,6}){
            GameMain game=fixture(memory,pattern);byte[] bytes=placement(height,yaw,objectType);DataInputStream stream=new DataInputStream(new ByteArrayInputStream(bytes));
            if(!(Boolean)load.invoke(game,stream)||stream.available()!=0)throw new AssertionError("Original placement MDT was not fully accepted");
            SPlaceWeaponElem pickup=((SPlaceWeaponElem[])OriginalEnemyShotProbe.get(game,"placeWeaponElems"))[0];SVitalElem suit=((SVitalElem[])OriginalEnemyShotProbe.get(game,"vitalElems"))[0];SStageObjElem object=((SStageObjElem[])OriginalEnemyShotProbe.get(game,"stageObjElems"))[0];
            ESVector player=(ESVector)OriginalEnemyShotProbe.get(game,"masterInitPos");
            System.out.println("playerStartup,"+pattern+","+HexFormat.of().formatHex(bytes)+","+player.v[0]+","+player.v[1]+","+(-player.v[2])+","+OriginalEnemyShotProbe.get(game,"masterInitAngY"));
            System.out.println("entityPlacement,"+pattern+","+HexFormat.of().formatHex(bytes)+","+pickup.pos.v[0]+","+pickup.pos.v[1]+","+(-pickup.pos.v[2])+","+suit.pos.v[0]+","+suit.pos.v[1]+","+(-suit.pos.v[2])+","+suit.InitAngY+","+object.pos.v[0]+","+object.pos.v[1]+","+(-object.pos.v[2])+","+(pickup.isEnable?1:0)+","+(suit.isEnable?1:0)+","+(object.isEnable?1:0));
        }
    }
}
