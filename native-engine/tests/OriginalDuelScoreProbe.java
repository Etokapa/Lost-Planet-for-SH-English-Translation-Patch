import java.io.*;
import java.lang.invoke.MethodHandles;
import java.lang.reflect.*;
import java.util.*;
import java.util.function.Consumer;
import java.util.jar.JarFile;
import java.util.zip.*;
import org.objectweb.asm.*;
import sun.misc.Unsafe;

// Build-only oracle: copies the original combo and displayed-point instruction
// blocks into nestmate helpers. No production bytecode or original JAR is edited.
public final class OriginalDuelScoreProbe implements Opcodes {
    static int auditedClasses,reflectiveWrites;
    static final Map<String,Integer> scoreWrites=new TreeMap<>();
    static void auditScore(InputStream bytes,int depth)throws Exception{
        if(depth>3)throw new AssertionError("Excessive original archive nesting");
        try(ZipInputStream archive=new ZipInputStream(bytes,java.nio.charset.Charset.forName("windows-31j"))){for(ZipEntry entry;(entry=archive.getNextEntry())!=null;){
            if(entry.getName().endsWith(".jar")){auditScore(new ByteArrayInputStream(archive.readAllBytes()),depth+1);continue;}
            if(!entry.getName().endsWith(".class"))continue;++auditedClasses;
            new ClassReader(archive.readAllBytes()).accept(new ClassVisitor(ASM9){
                String type;
                @Override public void visit(int version,int access,String name,String signature,String parent,String[] interfaces){type=name;}
                @Override public MethodVisitor visitMethod(int access,String name,String descriptor,String signature,String[] exceptions){return new MethodVisitor(ASM9){
                    @Override public void visitFieldInsn(int opcode,String owner,String field,String desc){if(opcode==PUTFIELD&&owner.equals("GameMain")&&field.equals("TempOnlinePoint1"))scoreWrites.merge(type+"."+name+descriptor,1,Integer::sum);}
                    @Override public void visitMethodInsn(int opcode,String owner,String method,String desc,boolean itf){if(owner.equals("java/lang/reflect/Field")&&method.startsWith("set"))++reflectiveWrites;}
                };}
            },ClassReader.SKIP_DEBUG|ClassReader.SKIP_FRAMES);
        }}
    }
    record Op(String field,String method,Consumer<MethodVisitor> emit){}
    static List<Op> instructions(byte[] code,String method){
        List<Op> ops=new ArrayList<>();
        new ClassReader(code).accept(new ClassVisitor(ASM9){
            public MethodVisitor visitMethod(int access,String name,String desc,String signature,String[] exceptions){
                if(!name.equals(method)||!desc.equals("()V"))return null;
                return new MethodVisitor(ASM9){
                    void add(Consumer<MethodVisitor> emit){ops.add(new Op(null,null,emit));}
                    public void visitFieldInsn(int op,String owner,String name,String desc){ops.add(new Op(op==GETFIELD?name:op==PUTFIELD?"write:"+name:null,null,v->v.visitFieldInsn(op,owner,name,desc)));}
                    public void visitMethodInsn(int op,String owner,String name,String desc,boolean itf){ops.add(new Op(null,name,v->v.visitMethodInsn(op,owner,name,desc,itf)));}
                    public void visitInsn(int op){add(v->v.visitInsn(op));}
                    public void visitIntInsn(int op,int n){add(v->v.visitIntInsn(op,n));}
                    public void visitVarInsn(int op,int n){add(v->v.visitVarInsn(op,n));}
                    public void visitJumpInsn(int op,Label label){add(v->v.visitJumpInsn(op,label));}
                    public void visitLabel(Label label){add(v->v.visitLabel(label));}
                    public void visitLdcInsn(Object value){add(v->v.visitLdcInsn(value));}
                    public void visitTypeInsn(int op,String type){add(v->v.visitTypeInsn(op,type));}
                    public void visitIincInsn(int n,int delta){add(v->v.visitIincInsn(n,delta));}
                    public void visitTableSwitchInsn(int min,int max,Label fallback,Label... labels){add(v->v.visitTableSwitchInsn(min,max,fallback,labels));}
                    public void visitLookupSwitchInsn(Label fallback,int[] keys,Label[] labels){add(v->v.visitLookupSwitchInsn(fallback,keys,labels));}
                };
            }
        },ClassReader.SKIP_DEBUG|ClassReader.SKIP_FRAMES);return ops;
    }
    static byte[] helper(byte[] code){
        ClassWriter output=new ClassWriter(ClassWriter.COMPUTE_FRAMES|ClassWriter.COMPUTE_MAXS);
        output.visit(V1_8,ACC_PUBLIC,"OriginalDuelScoreCalculation",null,"java/lang/Object",null);
        for(String name:new String[]{"combo","display","hit","end"}){
            List<Op> ops=instructions(code,name.equals("combo")?"DriveOnMain":name.equals("display")?"DrawOnMain":name.equals("hit")?"DriveBullet":"Drive");
            String marker=name.equals("combo")?"ComboPhase":name.equals("display")?"OnlinePoint1":name.equals("hit")?"write:Combo":"Combo";int markerAt=-1,start=-1,end=-1;
            for(int i=0;i<ops.size();i++)if(marker.equals(ops.get(i).field)){markerAt=i;break;}
            if(name.equals("hit")){
                start=markerAt-2;for(int i=markerAt+1;i<ops.size();i++)if("write:ComboPhase".equals(ops.get(i).field)){end=i+1;break;}
            }else if(name.equals("end")){
                start=markerAt-2;for(int i=markerAt+1;i<ops.size();i++)if("GameP2p".equals(ops.get(i).field)){end=i-1;break;}
            }else if(name.equals("combo")){
                for(int i=0;i<markerAt;i++)if("GmGameMode".equals(ops.get(i).field))start=i-1;
                for(int i=markerAt+1;i<ops.size();i++)if("GmGameMode".equals(ops.get(i).field)){end=i-1;break;}
            }else{
                for(int i=0;i<markerAt;i++)if("GmGameMode".equals(ops.get(i).field))start=i-1;
                for(int i=markerAt+1;i<ops.size();i++)if("SetConpaneOnlinePoint".equals(ops.get(i).method)){end=i+2;break;}
            }
            if(start<0||markerAt<0||end<=markerAt)throw new IllegalStateException("Original "+name+" block boundaries changed");
            MethodVisitor target=output.visitMethod(ACC_PUBLIC|ACC_STATIC,name,"(LGameMain;)V",null,null);target.visitCode();
            for(int i=start;i<end;i++)ops.get(i).emit.accept(target);
            target.visitInsn(RETURN);target.visitMaxs(0,0);target.visitEnd();
        }
        output.visitEnd();return output.toByteArray();
    }
    static final class Manager extends Mgr3d {
        Manager(){super(0,0,null,null,null,null);}
        @Override public void SetConpaneOnlinePoint(int rival,int player){}
    }
    static int get(GameMain game,String field)throws Exception{return (Integer)OriginalSwapProbe.get(game,field);}
    public static void main(String[] args)throws Exception{
        Field access=Unsafe.class.getDeclaredField("theUnsafe");access.setAccessible(true);OriginalSwapProbe.memory=(Unsafe)access.get(null);
        try(InputStream original=new FileInputStream(args[0])){auditScore(original,0);}
        if(!Modifier.isPrivate(GameMain.class.getDeclaredField("TempOnlinePoint1").getModifiers())||reflectiveWrites!=0)throw new AssertionError("Original score write audit is incomplete");
        Map<String,Integer> expected=new TreeMap<>();expected.put("GameMain.<init>(LCanvMain;LSceneMG;IILcom/docomostar/ui/graphics3d/Graphics3D;)V",1);
        expected.put("GameMain.Drive()V",1);expected.put("GameMain.DriveEnemyForCollisionCommon()V",9);expected.put("GameMain.DriveOnMain()V",1);expected.put("GameMain.DriveOnNextP2p(Z)V",1);expected.put("GameMain.InitConbo()V",1);expected.put("GameMain.MoveMan3()V",1);
        if(auditedClasses!=79||!scoreWrites.equals(expected))throw new AssertionError("Original earned-score writers changed: "+scoreWrites);
        System.out.println("scoreAudit,"+auditedClasses+","+scoreWrites.values().stream().mapToInt(Integer::intValue).sum()+","+reflectiveWrites);
        for(var entry:scoreWrites.entrySet())System.out.println("scoreWrite,"+entry.getKey()+","+entry.getValue());
        Method damage=GameMain.class.getDeclaredMethod("DriveEnemyForCollisionCommon");damage.setAccessible(true);AppGB.DBG_enemy_Invincibility=false;
        for(int army:new int[]{1,2})for(int shot:new int[]{1,2})for(int type:new int[]{23,25,30})for(boolean open:type==23?new boolean[]{false,true}:new boolean[]{true})for(int power:new int[]{0,1,500}){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(Manager.class));OriginalSwapProbe.set(game,"Army",army);OriginalSwapProbe.set(game,"GmGameMode",3);
            SEnemyElem[] enemies=new SEnemyElem[28];for(int i=0;i<28;i++){enemies[i]=new SEnemyElem();enemies[i].isEnable=false;}
            SEnemyElem enemy=enemies[0];enemy.type=type;enemy.isEnable=true;enemy.life=1;enemy.maxLife=500;enemy.isHit=true;enemy.subLifeAtHit=power;enemy.ArmyShot=shot;enemy.isGardState=open;
            ESVector[] vectors=new ESVector[5];for(int i=0;i<5;i++)vectors[i]=new ESVector();OriginalSwapProbe.set(game,"enemyElems",enemies);OriginalSwapProbe.set(game,"ForCollisionCommonVec",vectors);
            SHeatElem[] heats=new SHeatElem[30];for(int i=0;i<30;i++){heats[i]=new SHeatElem();heats[i].isEnable=true;}OriginalSwapProbe.set(game,"heatElems",heats);OriginalSwapProbe.set(game,"HeatScl",new ESVector[]{new ESVector()});
            damage.invoke(game);
            System.out.println("enemyCredit,"+army+","+shot+","+type+","+(open?1:0)+","+power+","+enemy.life+","+enemy.reqActCode+","+get(game,"TempOnlinePoint1")+","+get(game,"Combo")+","+get(game,"ComboPhase"));
        }
        byte[] original;try(JarFile jar=new JarFile(args[0]);InputStream source=jar.getInputStream(jar.getJarEntry("GameMain.class"))){original=source.readAllBytes();}
        List<Op> chronology=instructions(original,"DriveOnMain");int previous=-1;
        for(String stage:new String[]{"DriveEnemyHeadTotal","DriveEnemy","MoveMan3","DriveBullet"}){
            int at=-1;for(int i=0;i<chronology.size();i++)if(stage.equals(chronology.get(i).method)){at=i;break;}
            if(at<=previous)throw new AssertionError("Original combat stage order changed: "+stage);previous=at;
        }
        int comboAt=-1;for(int i=0;i<chronology.size();i++)if("ComboPhase".equals(chronology.get(i).field)){comboAt=i;break;}
        if(comboAt<=previous)throw new AssertionError("Combo tail precedes original combat");System.out.println("scoreStageOrder,1");
        byte[] code=helper(original);
        Class<?> calculation=MethodHandles.privateLookupIn(GameMain.class,MethodHandles.lookup()).defineHiddenClass(code,true,MethodHandles.Lookup.ClassOption.NESTMATE).lookupClass();
        Method combo=calculation.getMethod("combo",GameMain.class),display=calculation.getMethod("display",GameMain.class),hit=calculation.getMethod("hit",GameMain.class),end=calculation.getMethod("end",GameMain.class);
        for(int scenario=0;scenario<6;scenario++){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"GmGameMode",2);OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(Manager.class));
            OriginalSwapProbe.set(game,"TempOnlinePoint1",scenario==4?500:scenario==5?175:0);OriginalSwapProbe.set(game,"OnlinePoint1",scenario==4?450:scenario==5?2000:0);
            for(int frame=0;frame<96;frame++){
                OriginalSwapProbe.set(game,"PreCombo",get(game,"Combo"));
                int kill=scenario<4&&(frame==0||(scenario>0&&frame==3)||(scenario==2&&frame==70))?1:0;
                int broken=scenario==3&&frame==7?1:0,penalty=scenario==4&&frame==5?200:0;
                if(kill!=0){OriginalSwapProbe.set(game,"TempOnlinePoint1",get(game,"TempOnlinePoint1")+10);OriginalSwapProbe.set(game,"Combo",get(game,"Combo")+1);OriginalSwapProbe.set(game,"ComboPhase",1);}
                if(broken!=0){OriginalSwapProbe.set(game,"Combo",0);OriginalSwapProbe.set(game,"ComboPhase",2);}
                if(penalty!=0)OriginalSwapProbe.set(game,"OnlinePoint1",Math.max(0,get(game,"OnlinePoint1")-penalty));
                combo.invoke(null,game);display.invoke(null,game);
                System.out.println("duelScore,"+scenario+","+frame+","+kill+","+broken+","+penalty+","+get(game,"TempOnlinePoint1")+","+get(game,"OnlinePoint1")+","+get(game,"Combo")+","+get(game,"ComboCnt")+","+get(game,"ComboPhase")+","+get(game,"ComboPoint")+","+get(game,"TempComboPint"));
            }
        }
        for(int seed:new int[]{0,1,2,4})for(int kills:new int[]{0,1,2})for(int damagePower:new int[]{0,1,1000})for(boolean ending:new boolean[]{false,true}){
            GameMain game=OriginalSwapProbe.game();OriginalSwapProbe.set(game,"GmGameMode",2);OriginalSwapProbe.set(game,"m3d",OriginalSwapProbe.memory.allocateInstance(Manager.class));
            OriginalSwapProbe.set(game,"playerLife",1000);OriginalSwapProbe.set(game,"TempOnlinePoint1",100);OriginalSwapProbe.set(game,"OnlinePoint1",100);
            OriginalSwapProbe.set(game,"Combo",seed);OriginalSwapProbe.set(game,"ComboCnt",69);OriginalSwapProbe.set(game,"ComboPoint",seed>1?50+(seed-1)*10:0);
            for(int frame=0;frame<6;frame++){
                if(!ending||frame<=2){
                    OriginalSwapProbe.set(game,"PreCombo",get(game,"Combo"));int awards=frame==0?kills:frame==2||frame==3?1:0;
                    for(int kill=0;kill<awards;kill++){OriginalSwapProbe.set(game,"TempOnlinePoint1",get(game,"TempOnlinePoint1")+10);OriginalSwapProbe.set(game,"Combo",get(game,"Combo")+1);OriginalSwapProbe.set(game,"ComboPhase",1);}
                    if(frame==0&&damagePower>0)hit.invoke(null,game);
                    combo.invoke(null,game);display.invoke(null,game);if(ending&&frame==2)end.invoke(null,game);
                }
                System.out.println("comboRace,"+seed+","+kills+","+damagePower+","+(ending?1:0)+","+frame+","+get(game,"TempOnlinePoint1")+","+get(game,"OnlinePoint1")+","+get(game,"Combo")+","+get(game,"ComboCnt")+","+get(game,"ComboPhase")+","+get(game,"ComboPoint")+","+get(game,"TempComboPint"));
            }
        }
    }
}
