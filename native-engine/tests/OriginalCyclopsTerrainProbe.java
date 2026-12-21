import java.io.*;
import java.nio.file.*;
import java.lang.reflect.*;
import java.util.*;
import java.util.zip.*;
import sun.misc.Unsafe;
import com.docomostar.ui.util3d.Transform;
import com.docomostar.ui.util3d.Vector3D;
import org.objectweb.asm.*;

// Original geometry loader, wall/floor queries and Cyclops movement callbacks.
// Only render submission is silent; SDK vector/matrix math is pinned desktop math.
public final class OriginalCyclopsTerrainProbe {
    static int auditedClasses,armyInitializers,armyExternalWrites,reflectiveWrites;
    static void auditArmy(InputStream bytes,int depth)throws Exception {
        if(depth>3)throw new AssertionError("Excessive original archive nesting");
        try(ZipInputStream archive=new ZipInputStream(bytes,java.nio.charset.Charset.forName("windows-31j"))){for(ZipEntry entry;(entry=archive.getNextEntry())!=null;){
            if(entry.getName().endsWith(".jar")){auditArmy(new ByteArrayInputStream(archive.readAllBytes()),depth+1);continue;}
            if(!entry.getName().endsWith(".class"))continue;++auditedClasses;
            new ClassReader(archive.readAllBytes()).accept(new ClassVisitor(Opcodes.ASM9){
                String type;
                @Override public void visit(int v,int access,String name,String signature,String parent,String[] interfaces){type=name;}
                @Override public MethodVisitor visitMethod(int access,String name,String descriptor,String signature,String[] exceptions){return new MethodVisitor(Opcodes.ASM9){
                    int previous=-1;
                    @Override public void visitInsn(int opcode){previous=opcode;}
                    @Override public void visitVarInsn(int opcode,int variable){previous=-1;}
                    @Override public void visitMethodInsn(int opcode,String owner,String method,String desc,boolean itf){if(owner.equals("java/lang/reflect/Field")&&method.startsWith("set"))++reflectiveWrites;previous=-1;}
                    @Override public void visitFieldInsn(int opcode,String owner,String field,String desc){if(opcode==Opcodes.PUTFIELD&&owner.equals("SEnemyElem")&&field.equals("Army")){
                        if(type.equals("SEnemyElem")&&name.equals("<init>")&&previous==Opcodes.ICONST_0)++armyInitializers;else ++armyExternalWrites;}previous=-1;}
                };}
            },ClassReader.SKIP_DEBUG|ClassReader.SKIP_FRAMES);
        }}
    }
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}SChipElev[] layers;
        @Override public boolean GetElev(ESVector p,float x,float y,float z,int ceiling){return _getElev(layers[0],p,x,y,z,ceiling,0);}
        @Override public boolean GetElev(ESVector p,int ceiling){return _getElev(layers[0],p,ceiling,0);}
        @Override public boolean CollisionPlayerWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return _collisionWall(layers[4],a,b,p,n,e,save);}
        @Override public boolean CollisionInvisibleWall(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return _collisionWall(layers[3],a,b,p,n,e,save);}
        @Override public boolean CollisionGround(ESVector a,ESVector b,ESVector p,ESVector n,SElevElem e,boolean save){return _collisionWall(layers[0],a,b,p,n,e,save);}
        @Override public void SetObjPos(int i,ESVector p){}
        @Override public void SetObjAng(int i,ESVector p){}
        @Override public void SetObjUpperAng(int i,ESVector p){}
        @Override public void SetObjMotion(int i,int m){}
        @Override public void SetObjAnimFrame(int i,int f){}
    }
    static Manager manager()throws Exception {
        Manager manager=(Manager)OriginalSwapProbe.memory.allocateInstance(Manager.class);
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())){field.setAccessible(true);
            if(field.getType()==ESVector.class)field.set(manager,new ESVector());if(field.getType()==Transform.class)field.set(manager,new Transform());}
        return manager;
    }
    static GameMain game(Manager manager,int range)throws Exception {
        GameMain game=OriginalSwapProbe.game();for(Field field:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==Transform.class){field.setAccessible(true);field.set(game,new Transform());}
        for(Field field:Mgr3d.class.getDeclaredFields())if(!Modifier.isStatic(field.getModifiers())&&field.getType()==GameMain.class){field.setAccessible(true);field.set(manager,game);}
        OriginalSwapProbe.set(game,"m3d",manager);OriginalSwapProbe.set(game,"WallDis",range);OriginalSwapProbe.set(game,"WallPos",new ESVector());
        OriginalSwapProbe.set(game,"playerPos",new ESVector(0,500,0));return game;
    }
    static String vector(ESVector p){return "["+p.v[0]+","+p.v[1]+","+(-p.v[2])+"]";}
    static ESVector gameVector(float x,float y,float z){return new ESVector(x,y,-z);}
    static final class RecoveryRandom extends GRandom {
        java.util.Random random=new java.util.Random(12345);int calls;
        @Override public int RunInt(int bound){if(bound!=10)throw new AssertionError("Unexpected recovery RNG");++calls;return random.nextInt(bound);}
    }
    static final class ChainRandom extends GRandom {
        java.util.Random random;ArrayList<String> draws=new ArrayList<>();
        ChainRandom(long seed){random=new java.util.Random(seed);}
        @Override public int RunInt(int bound){if(bound!=100&&bound!=9)throw new AssertionError("Unexpected autonomous RNG");int result=random.nextInt(bound);draws.add("["+bound+","+result+"]");return result;}
    }
    static void autonomy(Manager manager,String input)throws Exception {
        Method order=GameMain.class.getDeclaredMethod("DriveEnemyOrderCommon"),drive=GameMain.class.getDeclaredMethod("DriveEnemy"),select=GameMain.class.getDeclaredMethod("DcyclopsTagPos",SEnemyElem.class);
        for(Method method:new Method[]{order,drive,select})method.setAccessible(true);
        for(int view=0;view<2;view++)for(int owner=-1;owner<2;owner++){
            GameMain game=game(manager,32000);OriginalSwapProbe.set(game,"Army",view+1);OriginalSwapProbe.set(game,"playerPos",gameVector(view*1000,100,view*2000));
            SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();posts[0].Army=owner<0?0:owner+1;OriginalSwapProbe.set(game,"stageObjElems",posts);
            SEnemyElem enemy=new SEnemyElem();enemy.Rival.Army=2-view;enemy.Rival.RivalPos.set(gameVector((1-view)*1000,100,(1-view)*2000));select.invoke(game,enemy);
            System.out.println("{\"targetCase\":true,\"view\":"+view+",\"owner\":"+owner+",\"target\":"+(enemy.TagPos.v[0]==0?0:1)+"}");
        }
        GameMain game=null;SEnemyElem enemy=null;ChainRandom random=null;int frames=0;
        for(String line:Files.readAllLines(Path.of(input))){String[] values=line.split(",");
            if(values[0].equals("start")){
                game=game(manager,Integer.parseInt(values[10]));random=new ChainRandom(Long.parseLong(values[2]));OriginalSwapProbe.set(game,"Ran",random);
                OriginalSwapProbe.set(game,"WallPos",gameVector(Float.parseFloat(values[11]),Float.parseFloat(values[12]),Float.parseFloat(values[13])));
                SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++){enemies[i]=new SEnemyElem();enemies[i].isEnable=false;}enemy=enemies[0];enemy.idx=1;enemy.type=23;enemy.isEnable=true;enemy.isActNow=false;enemy.actCode=1200;
                enemy.pos.set(gameVector(Float.parseFloat(values[3]),Float.parseFloat(values[4]),Float.parseFloat(values[5])));enemy.InitPos.set(gameVector(Float.parseFloat(values[6]),Float.parseFloat(values[7]),Float.parseFloat(values[8])));enemy.ang.set(0,Float.parseFloat(values[9]),0);
                enemy.CyWeapon=new SPlayerWeapon();enemy.CyWeapon.isEnableShot=false;OriginalSwapProbe.set(game,"enemyElems",enemies);OriginalSwapProbe.set(game,"nEnemyElems",1);
                SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();OriginalSwapProbe.set(game,"stageObjElems",posts);
                continue;
            }
            int scenario=Integer.parseInt(values[1]),age=Integer.parseInt(values[2]),owner=Integer.parseInt(values[3]);
            double[][] actors=new double[2][3];for(int id=0;id<2;id++)for(int axis=0;axis<3;axis++)actors[id][axis]=Double.parseDouble(values[4+id*3+axis]);
            int target=Math.hypot(actors[0][0]-enemy.pos.v[0],actors[0][2]+enemy.pos.v[2])<=Math.hypot(actors[1][0]-enemy.pos.v[0],actors[1][2]+enemy.pos.v[2])?0:1;
            // A shared host world projects the original local view onto the
            // selected actor. Neutral nearest-player selection is
            // native policy, not a claim about original P2P synchronization.
            OriginalSwapProbe.set(game,"Army",target+1);enemy.Rival.Army=2-target;
            ((SStageObjElem[])OriginalSwapProbe.get(game,"stageObjElems"))[0].Army=owner<0?0:owner+1;
            ESVector player=gameVector((float)actors[target][0],(float)actors[target][1],(float)actors[target][2]);OriginalSwapProbe.set(game,"playerPos",player);OriginalSwapProbe.set(game,"playerPrevPos",new ESVector(player));enemy.Rival.RivalPos.set(gameVector((float)actors[target^1][0],(float)actors[target^1][1],(float)actors[target^1][2]));
            ESVector[] history=new ESVector[10];for(int i=0;i<10;i++)history[i]=new ESVector(player);OriginalSwapProbe.set(game,"player10PrevPos",history);OriginalSwapProbe.set(game,"frame",100+age);
            if(values[10].equals("1"))enemy.nevec_isReqHitFound=true;random.draws.clear();order.invoke(game);
            int action=enemy.isReqAct?enemy.reqActCode:enemy.actCode,frame=enemy.isReqAct?0:enemy.nSerialFrames;drive.invoke(game);
            if(enemy.actCode!=action||enemy.nSerialFrames!=frame+1)throw new AssertionError("Original autonomous dispatch did not finish");
            System.out.println("{\"autonomous\":"+scenario+",\"age\":"+age+",\"owner\":"+owner+",\"target\":"+target+",\"action\":"+enemy.actCode+",\"frame\":"+enemy.nSerialFrames+",\"position\":"+vector(enemy.pos)+",\"angle\":"+enemy.ang.v[1]+",\"last\":"+vector((ESVector)OriginalSwapProbe.get(game,"LastPos"))+",\"previousAction\":"+enemy.PreMtn+",\"found\":"+enemy.nevec_isFoundNow+",\"hit\":"+enemy.nevec_isReqHitFound+",\"open\":"+enemy.isGardState+",\"active\":"+enemy.isActNow+",\"draws\":["+String.join(",",random.draws)+"]}");++frames;
        }
        System.err.println("Original autonomous chooser/dispatch: "+frames+" callbacks; 6 target-policy cases");
    }
    static void postGate(Manager manager)throws Exception {
        Method list=GameMain.class.getDeclaredMethod("ListActionDataPost");list.setAccessible(true);int cases=0;
        for(int mode:new int[]{0,2})for(int action:new int[]{1200,1211,1212})for(boolean enabled:new boolean[]{false,true})for(int ownership=0;ownership<3;ownership++)for(boolean overlap:new boolean[]{false,true})for(int position=0;position<5;position++){
            GameMain game=game(manager,32000);OriginalSwapProbe.set(game,"Army",1);OriginalSwapProbe.set(game,"GmGameMode",mode);
            ESVector player=gameVector(position==1?200:position==2?200.01f:0,position==3?180:position==4?180.01f:0,0);OriginalSwapProbe.set(game,"playerPos",player);
            SStageObjElem[] posts=new SStageObjElem[8];for(int i=0;i<8;i++)posts[i]=new SStageObjElem();posts[0].isEnable=true;posts[0].type=1;posts[0].Army=ownership==0?0:1;posts[0].dataPost_switch=(short)(ownership==1?1:0);
            posts[1].isEnable=overlap;posts[1].type=1;OriginalSwapProbe.set(game,"stageObjElems",posts);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++){enemies[i]=new SEnemyElem();enemies[i].isEnable=false;}enemies[0].type=23;enemies[0].No=0;enemies[0].actCode=action;enemies[0].isEnable=enabled;OriginalSwapProbe.set(game,"enemyElems",enemies);
            list.invoke(game);Object selected=OriginalSwapProbe.get(game,"pActionDataPost");int index=(boolean)OriginalSwapProbe.get(game,"isEnableActionDataPost")?(selected==posts[0]?0:1):-1;
            System.out.println("{\"postGate\":true,\"mode\":"+mode+",\"action\":"+action+",\"enabled\":"+enabled+",\"ownership\":"+ownership+",\"overlap\":"+overlap+",\"position\":"+vector(player)+",\"selected\":"+index+"}");++cases;
        }
        System.err.println("Original post eligibility/guardian priority: "+cases+" cases");
    }
    public static void main(String[] args)throws Exception {
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        auditArmy(Files.newInputStream(Path.of(args[1])),0);
        if(armyInitializers!=1||armyExternalWrites!=0||reflectiveWrites!=0)throw new AssertionError("Guardian neutrality not proven by original bytecode audit");
        System.out.println("{\"guardianArmyAudit\":true,\"classes\":"+auditedClasses+",\"zeroInitializers\":"+armyInitializers+",\"externalWrites\":"+armyExternalWrites+",\"reflectiveWrites\":"+reflectiveWrites+"}");
        Transform.desktopMath=Vector3D.desktopMath=true;Manager manager=manager();manager.layers=new SChipElev[5];
        byte[] originalGeometry=null;
        try(ZipFile main=new ZipFile(args[1])){
            ZipEntry stage=main.getEntry("stage.jar");if(stage==null)throw new AssertionError("Original stage.jar missing");
            try(ZipInputStream archive=new ZipInputStream(main.getInputStream(stage))){for(ZipEntry entry;(entry=archive.getNextEntry())!=null;)if(entry.getName().equals("stage8Area1.elv")){originalGeometry=archive.readAllBytes();break;}}
        }
        if(originalGeometry==null||!Arrays.equals(originalGeometry,Files.readAllBytes(Path.of(args[0]))))throw new AssertionError("Converted arena differs from original packaged geometry");
        try(DataInputStream input=new DataInputStream(new ByteArrayInputStream(originalGeometry))){
            if(input.readInt()!=1280329028||input.readInt()!=109)throw new AssertionError("Unexpected original arena geometry");
            for(int i=0;i<5;i++){manager.layers[i]=new SChipElev();if(!manager._loadGeomData(manager.layers[i],"","",input))throw new AssertionError("Original geometry loader failed");}
        }
        ArrayList<float[]> seeds=new ArrayList<>();
        for(int layer:new int[]{0,3,4}){SChipElev geometry=manager.layers[layer];for(int sample=0;sample<4&&sample<geometry.nElems;sample++){
            SElevElem triangle=geometry.pElems[sample*geometry.nElems/4];float x=0,y=0,z=0;for(int i=0;i<3;i++){x+=triangle.vertXs[i]/3f;y+=triangle.vertYs[i]/3f;z+=triangle.vertZs[i]/3f;}
            float nx=triangle.normal.v[0],nz=triangle.normal.v[2],length=(float)Math.hypot(nx,nz);
            if(layer==0)seeds.add(new float[]{x,y-25,z,30,0,20});
            else if(length>0)seeds.add(new float[]{x+nx/length*40,y,z+nz/length*40,-nx/length*80,0,-nz/length*80});
        }}
        seeds.add(new float[]{30000,500,30000,20,0,20}); // Missing floor, outside authored geometry.
        seeds.add(new float[]{0,500,0,800,0,0}); // Exact boundary is outside.
        seeds.add(new float[]{0,500,0,799.9f,0,0}); // Truncated square/distance inside.
        Method collision=GameMain.class.getDeclaredMethod("DCyclopsCollisionWall",SEnemyElem.class,ESVector.class);collision.setAccessible(true);
        int id=0,steps=0,frames=0,chains=0;
        for(float[] seed:seeds){int range=id>=seeds.size()-2?100:32000;
            for(int prior=0;prior<2;prior++){
                GameMain game=game(manager,range);SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.type=23;enemy.isEnable=enemy.isActNow=true;
                enemy.pos.set(gameVector(seed[0],seed[1],seed[2]));enemy.prevPos.set(gameVector(seed[0]-prior*5,seed[1]+prior*20,seed[2]));
                ESVector start=new ESVector(enemy.pos),previous=new ESVector(enemy.prevPos),delta=gameVector(seed[3],seed[4],seed[5]);boolean grounded=(boolean)collision.invoke(game,enemy,delta);
                System.out.println("{\"step\":true,\"id\":"+id+",\"prior\":"+prior+",\"range\":"+range+",\"start\":"+vector(start)+",\"previous\":"+vector(previous)+",\"delta\":"+vector(delta)+",\"position\":"+vector(enemy.pos)+",\"grounded\":"+grounded+",\"wall\":"+enemy.isWallHit+"}");++steps;
            }
            if(id<8)for(int action:new int[]{1205,1206,1208,1210}){
                GameMain game=game(manager,range);SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.type=23;enemy.isEnable=enemy.isActNow=true;
                enemy.pos.set(gameVector(seed[0],seed[1],seed[2]));enemy.InitPos.set(gameVector(seed[0]+2000,seed[1],seed[2]+1000));enemy.ang.set(0,137.25f,0);
                ESVector start=new ESVector(enemy.pos);String method=action==1205?"DCyclopsMove1":action==1206?"DCyclopsMove2":action==1208?"DCyclopsReturn":"DCyclopsMove3";
                Method move=GameMain.class.getDeclaredMethod(method,SEnemyElem.class);move.setAccessible(true);
                for(int frame=0;frame<30&&enemy.isActNow;frame++){
                    enemy.prevPos.set(enemy.pos);move.invoke(game,enemy);
                    System.out.println("{\"chain\":"+chains+",\"id\":"+id+",\"action\":"+action+",\"frame\":"+frame+",\"range\":"+range+",\"start\":"+vector(start)+",\"home\":"+vector(enemy.InitPos)+",\"position\":"+vector(enemy.pos)+",\"angle\":"+enemy.ang.v[1]+",\"wall\":"+enemy.isWallHit+",\"ending\":"+(!enemy.isActNow)+"}");++frames;
                }++chains;
            }++id;
        }
        System.err.println("Original arena Cyclops: "+steps+" collision cases; "+chains+" supplied movement chains / "+frames+" callbacks");
        Method down=GameMain.class.getDeclaredMethod("DCyclopsDead2",SEnemyElem.class),rise=GameMain.class.getDeclaredMethod("DCyclopsIn",SEnemyElem.class),commit=GameMain.class.getDeclaredMethod("ExecReqAct",SEnemyElem.class),walk=GameMain.class.getDeclaredMethod("DCyclopsMove1",SEnemyElem.class);
        for(Method method:new Method[]{down,rise,commit,walk})method.setAccessible(true);
        int cycles=0,recoveryFrames=0;
        for(boolean missing:new boolean[]{false,true})for(float roll:new float[]{0,170,-179}){
            GameMain game=game(manager,32000);OriginalSwapProbe.set(game,"playerFootDownLevel",7);RecoveryRandom random=new RecoveryRandom();OriginalSwapProbe.set(game,"Ran",random);
            OriginalSwapProbe.set(game,"LastPos",gameVector(28000,123,29000));SSnowSplashElem[] effects=new SSnowSplashElem[20];for(int i=0;i<20;i++)effects[i]=new SSnowSplashElem();OriginalSwapProbe.set(game,"snowSplashElems",effects);
            float[] seed=seeds.get(0);SEnemyElem enemy=new SEnemyElem();enemy.idx=1;enemy.type=23;enemy.actCode=1212;enemy.isEnable=enemy.isActNow=true;
            enemy.pos.set(missing?gameVector(30000,500,30000):gameVector(seed[0],seed[1]+325,seed[2]));enemy.InitPos.set(enemy.pos);enemy.ang.set(0,0,roll);ESVector start=new ESVector(enemy.pos);
            SEnemyElem writer=new SEnemyElem();writer.idx=2;writer.type=23;writer.isEnable=writer.isActNow=true;writer.pos.set(gameVector(24000,400,25000));writer.prevPos.set(writer.pos);
            boolean ended=false;
            for(int age=0;age<300;age++){
                if(enemy.isReqAct)commit.invoke(game,enemy);int action=enemy.actCode,frame=enemy.nSerialFrames;enemy.prevPos.set(enemy.pos);
                for(SSnowSplashElem effect:effects)effect.isEnable=false;
                (action==1212?down:rise).invoke(game,enemy);
                // Original LastPos is shared. Another guardian's moving callback
                // changes the missing-floor fallback on the following frame.
                if(age==10)walk.invoke(game,writer);
                System.out.println("{\"recovery\":"+cycles+",\"age\":"+age+",\"action\":"+action+",\"frame\":"+frame+",\"missing\":"+missing+",\"initialRoll\":"+roll+",\"start\":"+vector(start)+",\"position\":"+vector(enemy.pos)+",\"last\":"+vector((ESVector)OriginalSwapProbe.get(game,"LastPos"))+",\"roll\":"+enemy.ang.v[2]+",\"up\":"+enemy.UpCnt+",\"down\":"+enemy.CyTag+",\"ending\":"+(!enemy.isActNow)+",\"rngCalls\":"+random.calls+"}");++recoveryFrames;
                if(action==1211&&!enemy.isActNow){ended=true;break;}
            }
            if(!ended)throw new AssertionError("Original guardian did not recover");++cycles;
        }
        System.err.println("Original guardian down/recovery: "+cycles+" cycles / "+recoveryFrames+" callbacks");
        postGate(manager);
        if(args.length>2)autonomy(manager,args[2]);
        Transform.desktopMath=Vector3D.desktopMath=false;
    }
}
