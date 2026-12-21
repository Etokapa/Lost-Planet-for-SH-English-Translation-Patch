import java.io.*;
import java.lang.reflect.*;
import java.lang.invoke.MethodHandles;
import java.nio.file.*;
import java.util.*;
import java.util.jar.*;
import org.objectweb.asm.*;
import sun.misc.Unsafe;

/** Build-only oracle. Executes the original score instructions and original
 * MissionResult method; no hand-reimplemented reference formula or graphics. */
public final class OriginalScoreProbe extends ClassLoader implements Opcodes {
    static byte[] scoreCode(byte[] original) {
        ClassWriter output=new ClassWriter(ClassWriter.COMPUTE_FRAMES|ClassWriter.COMPUTE_MAXS);
        output.visit(V1_8,ACC_PUBLIC,"OriginalScoreCalculation",null,"java/lang/Object",null);
        MethodVisitor target=output.visitMethod(ACC_PUBLIC|ACC_STATIC,"calculate","(LGameMain;)I",null,null);
        target.visitCode();boolean[] found={false};
        new ClassReader(original).accept(new ClassVisitor(ASM9){
            public MethodVisitor visitMethod(int access,String name,String descriptor,String signature,String[] exceptions){
                if(!name.equals("DrawOnMissionComplete")||!descriptor.equals("()V"))return null;
                return new MethodVisitor(ASM9){
                    boolean copying,storedScore,finished;Label end;
                    public void visitFieldInsn(int opcode,String owner,String name,String desc){
                        if(!copying&&!finished&&opcode==GETFIELD&&owner.equals("GameMain")&&name.equals("scoreFactor1")){
                            copying=true;target.visitVarInsn(ALOAD,0);
                        }
                        if(copying)target.visitFieldInsn(opcode,owner,name,desc);
                    }
                    public void visitVarInsn(int opcode,int index){if(copying){target.visitVarInsn(opcode,index);if(opcode==ISTORE&&index==6)storedScore=true;}}
                    public void visitJumpInsn(int opcode,Label label){if(copying){target.visitJumpInsn(opcode,label);if(storedScore&&opcode==IF_ICMPLE)end=label;}}
                    public void visitLabel(Label label){if(copying){target.visitLabel(label);if(label==end){
                        target.visitVarInsn(ILOAD,6);target.visitInsn(IRETURN);copying=false;finished=true;found[0]=true;
                    }}}
                    public void visitInsn(int opcode){if(copying)target.visitInsn(opcode);}
                    public void visitIntInsn(int opcode,int value){if(copying)target.visitIntInsn(opcode,value);}
                    public void visitLdcInsn(Object value){if(copying)target.visitLdcInsn(value);}
                    public void visitTypeInsn(int opcode,String type){if(copying)target.visitTypeInsn(opcode,type);}
                    public void visitMethodInsn(int opcode,String owner,String name,String desc,boolean itf){if(copying)target.visitMethodInsn(opcode,owner,name,desc,itf);}
                    public void visitIincInsn(int index,int amount){if(copying)target.visitIincInsn(index,amount);}
                };
            }
        },ClassReader.SKIP_DEBUG|ClassReader.SKIP_FRAMES);
        if(!found[0])throw new IllegalStateException("Original score block boundaries changed; refusing a substituted oracle");
        target.visitMaxs(0,0);target.visitEnd();output.visitEnd();return output.toByteArray();
    }
    static void set(Object object,String name,int value)throws Exception{
        Field field=object.getClass().getDeclaredField(name);field.setAccessible(true);field.setInt(object,value);
    }
    public static void main(String[] args)throws Exception{
        if(args.length!=3)throw new IllegalArgumentException("OriginalScoreProbe <original.jar> <native-cases.csv> <results.csv>");
        Field unsafe=Unsafe.class.getDeclaredField("theUnsafe");unsafe.setAccessible(true);Unsafe memory=(Unsafe)unsafe.get(null);
        GameMain game=(GameMain)memory.allocateInstance(GameMain.class);Mgr3d manager=(Mgr3d)memory.allocateInstance(Mgr3d.class);
        Field owner=Mgr3d.class.getDeclaredField("gm");owner.setAccessible(true);owner.set(manager,game);
        byte[] code;try(JarFile jar=new JarFile(args[0]);InputStream source=jar.getInputStream(jar.getJarEntry("GameMain.class"))){code=scoreCode(source.readAllBytes());}
        Class<?> calculation=MethodHandles.privateLookupIn(GameMain.class,MethodHandles.lookup())
            .defineHiddenClass(code,true,MethodHandles.Lookup.ClassOption.NESTMATE).lookupClass();
        Method score=calculation.getMethod("calculate",GameMain.class);int compared=0;
        try(BufferedReader input=Files.newBufferedReader(Path.of(args[1]));PrintWriter output=new PrintWriter(Files.newBufferedWriter(Path.of(args[2])))){
            output.println("mission,ticks,points,damage,originalScore,originalRank");
            for(String line;(line=input.readLine())!=null;){if(line.startsWith("mission,"))continue;
                String[] values=line.split(",");if(values.length!=17)throw new IOException("Malformed score case");
                int[] n=new int[16];for(int i=0;i<n.length;i++)n[i]=Integer.parseInt(values[i+1]);
                set(game,"rankBoundary1",n[0]);set(game,"rankBoundary2",n[1]);set(game,"rankBoundary3",n[2]);
                set(game,"scoreFactor1",n[4]);set(game,"scoreFactor2",n[5]);set(game,"scoreFactor3",n[6]);
                set(game,"nTimeFrames",n[10]/3);set(game,"NowPlayerPoint",n[11]);set(game,"playerDum",n[12]);
                int originalScore=(Integer)score.invoke(null,game),rank=manager.MissionResult(originalScore);
                output.println(values[0]+","+n[10]+","+n[11]+","+n[12]+","+originalScore+","+rank);
                if(originalScore!=n[13]||rank!=n[14])throw new IllegalStateException("Native score/rank mismatch: "+line+" original="+originalScore+"/"+rank);
                ++compared;
            }
        }
        System.out.println("Original scoring bytecode and original Mgr3d ranks matched "+compared+" native cases");
    }
}
