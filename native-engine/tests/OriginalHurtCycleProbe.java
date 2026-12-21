import java.io.*;
import java.lang.invoke.MethodHandles;
import java.lang.reflect.*;
import java.util.*;
import java.util.jar.JarFile;
import java.util.zip.*;
import org.objectweb.asm.*;
import sun.misc.Unsafe;

// Build-only coupled MoveMan3/pose/ProcPlayerState timeline. The immunity
// countdown is the exact original DriveOnMain tail, copied into a nestmate.
// Supplied initial damage state; no collision, input handler or world simulation.
public final class OriginalHurtCycleProbe implements Opcodes {
    static int classes,reads,writes,reflection;
    static void audit(InputStream bytes)throws Exception{
        try(ZipInputStream zip=new ZipInputStream(bytes,java.nio.charset.Charset.forName("windows-31j"))){for(ZipEntry entry;(entry=zip.getNextEntry())!=null;){
            if(entry.getName().endsWith(".jar")){audit(new ByteArrayInputStream(zip.readAllBytes()));continue;}
            if(!entry.getName().endsWith(".class"))continue;++classes;
            new ClassReader(zip.readAllBytes()).accept(new ClassVisitor(ASM9){String type;
                public void visit(int version,int access,String name,String signature,String parent,String[] interfaces){type=name;}
                public MethodVisitor visitMethod(int access,String name,String descriptor,String signature,String[] exceptions){return new MethodVisitor(ASM9){
                    public void visitFieldInsn(int opcode,String owner,String field,String desc){if(owner.equals("GameMain")&&field.equals("playerToEnemy")){
                        if(opcode==GETFIELD&&type.equals("GameMain")&&name.equals("RespDamageVital"))++reads;
                        else if(opcode==PUTFIELD&&type.equals("GameMain")&&name.equals("<init>"))++writes;
                        else throw new AssertionError("Unexpected playerToEnemy access: "+type+"."+name);
                    }}
                    public void visitMethodInsn(int opcode,String owner,String method,String desc,boolean itf){if(owner.equals("java/lang/reflect/Field")&&method.startsWith("set"))++reflection;}
                };}
            },ClassReader.SKIP_DEBUG|ClassReader.SKIP_FRAMES);
        }}
    }
    static final class Sound extends AppSndMgr {@Override public void PlaySE(int index){}}
    static int get(GameMain game,String field)throws Exception{return (Integer)OriginalSwapProbe.get(game,field);}
    static boolean flag(GameMain game,String field)throws Exception{return (Boolean)OriginalSwapProbe.get(game,field);}
    static byte[] countdown(byte[] code){
        var ops=OriginalDuelScoreProbe.instructions(code,"DriveOnMain");int recover=-1,marker=-1,end=-1;
        for(int i=0;i<ops.size();i++)if("RecoverLife".equals(ops.get(i).method()))recover=i;
        for(int i=recover+1;i<ops.size();i++)if("isSpecialIgnoreDamage".equals(ops.get(i).field())){marker=i;break;}
        for(int i=marker+1;i<ops.size();i++)if("playerIsMove".equals(ops.get(i).field())){end=i-1;break;}
        if(recover<0||marker<=recover||end<=marker)throw new AssertionError("Original immunity tail boundaries changed");
        int counterWrites=0,flagWrites=0;
        for(int i=marker-1;i<end;i++){if("write:nSpecialIgnoreDamageRestFrames".equals(ops.get(i).field()))counterWrites++;if("write:isSpecialIgnoreDamage".equals(ops.get(i).field()))flagWrites++;}
        if(counterWrites!=2||flagWrites!=1)throw new AssertionError("Original immunity tail writes changed");
        ClassWriter output=new ClassWriter(ClassWriter.COMPUTE_FRAMES|ClassWriter.COMPUTE_MAXS);output.visit(V1_8,ACC_PUBLIC,"OriginalHurtCountdown",null,"java/lang/Object",null);
        MethodVisitor target=output.visitMethod(ACC_PUBLIC|ACC_STATIC,"tick","(LGameMain;)V",null,null);target.visitCode();
        for(int i=marker-1;i<end;i++)ops.get(i).emit().accept(target);
        target.visitInsn(RETURN);target.visitMaxs(0,0);target.visitEnd();output.visitEnd();return output.toByteArray();
    }
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        try(InputStream bytes=new FileInputStream(args[0])){audit(bytes);}if(classes!=79||reads!=1||writes!=1||reflection!=0)throw new AssertionError("Original playerToEnemy access audit changed");
        System.out.println("contactVectorAudit,"+classes+","+reads+","+writes+","+reflection);
        byte[] original;try(JarFile jar=new JarFile(args[0]);InputStream source=jar.getInputStream(jar.getJarEntry("GameMain.class"))){original=source.readAllBytes();}
        Class<?> timer=MethodHandles.privateLookupIn(GameMain.class,MethodHandles.lookup()).defineHiddenClass(countdown(original),true,MethodHandles.Lookup.ClassOption.NESTMATE).lookupClass();
        Method tail=timer.getMethod("tick",GameMain.class),move=GameMain.class.getDeclaredMethod("MoveMan3"),advance=GameMain.class.getDeclaredMethod("ProcPlayerState"),pose=GameMain.class.getDeclaredMethod("DriveDummyManPause3");
        move.setAccessible(true);advance.setAccessible(true);pose.setAccessible(true);
        for(int initial:new int[]{30,40,32,42}){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"playerState",initial);OriginalSwapProbe.set(game,"playerStateRestFrame",initial==30||initial==40?6:25);OriginalSwapProbe.set(game,"playerLife",900);OriginalSwapProbe.set(game,"isPlayerOnGround",true);
            OriginalSwapProbe.set(game,"isEnableAnchor",true);
            for(int frame=0;frame<54;frame++){
                move.invoke(game);pose.invoke(game);
                int state=get(game,"playerState"),stateFrame=get(game,"playerStateContinueFrame"),action=get(game,"playerAnimCode"),animFrame=get(game,"playerAnimFrame");
                boolean immune=flag(game,"isPlayerIgnoreDamage"),anchor=flag(game,"isEnableAnchor");
                advance.invoke(game);tail.invoke(null,game);
                System.out.println("hurtCycle,"+initial+","+frame+","+state+","+stateFrame+","+action+","+animFrame+","+(immune?1:0)+","+(anchor?1:0)+","+get(game,"playerState")+","+get(game,"nSpecialIgnoreDamageRestFrames")+","+(flag(game,"isSpecialIgnoreDamage")?1:0));
            }
        }
        Method contact=GameMain.class.getDeclaredMethod("RespDamage",SEnemyElem.class);contact.setAccessible(true);AppGB.DBG_Invincibility=false;
        for(int state:new int[]{0,84})for(float yaw:new float[]{0,89.75f,179.75f,-90})for(boolean heavy:new boolean[]{false,true})
          for(float[] point:new float[][]{{0,-500},{500,0},{-500,0},{0,500},{500,-1},{500,1},{-500,-1},{-500,1},{0,0}}){
            GameMain game=OriginalSwapProbe.game();Mgr3d manager=(Mgr3d)OriginalSwapProbe.memory.allocateInstance(Mgr3d.class);Field gm=Mgr3d.class.getDeclaredField("gm");gm.setAccessible(true);gm.set(manager,game);OriginalSwapProbe.set(game,"m3d",manager);
            SceneMG scene=(SceneMG)OriginalSwapProbe.memory.allocateInstance(SceneMG.class);scene.SndMgr=(Sound)OriginalSwapProbe.memory.allocateInstance(Sound.class);OriginalSwapProbe.set(game,"smg",scene);
            OriginalSwapProbe.set(game,"playerState",state);OriginalSwapProbe.set(game,"playerLife",1000);((ESVector)OriginalSwapProbe.get(game,"playerAng")).set(0,yaw,0);
            SEnemyElem enemy=new SEnemyElem();enemy.type=heavy?12:10;enemy.actCode=101;enemy.power_1=enemy.power_2=100;enemy.pos.set(point[0],0,-point[1]);
            contact.invoke(game,enemy);
            System.out.println("contactDamage,"+state+","+yaw+","+(heavy?1:0)+","+point[0]+","+point[1]+","+get(game,"playerLife")+","+get(game,"playerDum")+","+get(game,"playerState"));
        }
        Method vitalContact=GameMain.class.getDeclaredMethod("RespDamageVital",SEnemyElem.class);vitalContact.setAccessible(true);
        for(int kind=0;kind<5;kind++)for(int life:new int[]{50,1000})for(int position:new int[]{0,1000})for(float yaw:new float[]{0,89.75f,179.75f,-90})
          for(float[] point:new float[][]{{0,-500},{500,0},{-500,0},{0,500},{500,-1},{500,1},{-500,-1},{-500,1},{0,0}}){
            GameMain game=OriginalSwapProbe.game();Mgr3d manager=(Mgr3d)OriginalSwapProbe.memory.allocateInstance(Mgr3d.class);Field gm=Mgr3d.class.getDeclaredField("gm");gm.setAccessible(true);gm.set(manager,game);OriginalSwapProbe.set(game,"m3d",manager);
            OriginalSwapProbe.set(game,"playerState",1000);((ESVector)OriginalSwapProbe.get(game,"playerPos")).set(position,0,position);((ESVector)OriginalSwapProbe.get(game,"playerAng")).set(0,yaw,0);
            SVitalElem suit=new SVitalElem();suit.life=life;OriginalSwapProbe.set(game,"pRideVital",suit);SEnemyElem enemy=new SEnemyElem();enemy.type=kind==0?10:kind<3?11:20;enemy.actCode=new int[]{101,204,205,601,606}[kind];enemy.power_1=enemy.power_2=100;enemy.pos.set(point[0],0,-point[1]);
            vitalContact.invoke(game,enemy);
            System.out.println("vitalContact,"+kind+","+life+","+position+","+yaw+","+point[0]+","+point[1]+","+suit.life+","+get(game,"playerState"));
        }
    }
}
