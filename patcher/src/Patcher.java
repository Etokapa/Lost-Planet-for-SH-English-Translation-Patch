package lpsh.patcher;

import com.google.gson.*;
import lpsh.nativeclient.assets.WindowsAssetCompiler;
import java.io.*;
import java.nio.*;
import java.nio.charset.*;
import java.nio.file.*;
import java.security.SecureRandom;
import java.util.*;
import java.util.function.Consumer;
import java.util.regex.Pattern;
import javax.swing.*;
import java.awt.*;
import java.awt.datatransfer.DataFlavor;

public final class Patcher {
    private static final String CLEAN="c5606c13c71bf70902d43f3071cd707ded0e21c961970fc8619c79a926b061c6";
    private static final int[] MISSIONS={4,3,4,4,5,4,6,6};
    private static final Charset JAM=StandardCharsets.ISO_8859_1;
    private static final Gson JSON=new GsonBuilder().setPrettyPrinting().create();
    private static final Path KIT=Path.of(System.getProperty("lpsh.kit",".")).toAbsolutePath().normalize();
    enum Target {preservation,windows,both}
    record Request(Path jam,Path jar,Path sp,Path output,Target target,boolean unlock){}
    record Inputs(String jam,byte[] jar,byte[] sp,int header){}
    record Result(String target,Path output,String error){}
    private static String kitVersion(){
        try{return Files.readString(KIT.resolve("kit/revision.txt")).strip();}
        catch(IOException unavailable){return "development build";}
    }

    public static void main(String[] args) {
        try {
            if(args.length==2&&args[0].equals("--utf8-args"))
                args=JSON.fromJson(new String(Base64.getDecoder().decode(args[1]),StandardCharsets.UTF_8),String[].class);
            if(args.length==0){SwingUtilities.invokeLater(Patcher::gui);return;}
            if(args[0].equals("--help")){
                System.out.println("Patcher --jam FILE --jar FILE --sp FILE --output FOLDER --target preservation|windows|both [--unlock-phone]");
                return;
            }
            if(args.length==1&&args[0].equals("--version")){System.out.println(kitVersion());return;}
            if(args[0].equals("--make-delta")&&args.length==4){
                Delta.create(Path.of(args[1]),Path.of(args[2]),Path.of(args[3]));return;
            }
            var values=new HashMap<String,String>();boolean unlock=false;
            for(int i=0;i<args.length;i++){
                String key=args[i];
                if(key.equals("--unlock-phone")&&!unlock){unlock=true;continue;}
                if(!Set.of("--jam","--jar","--sp","--output","--target").contains(key)||i+1>=args.length||
                   values.putIfAbsent(key,args[++i])!=null)throw new IOException("Invalid or repeated option: "+key+". See --help.");
            }
            var request=new Request(requiredPath(values,"--jam"),requiredPath(values,"--jar"),requiredPath(values,"--sp"),
                requiredPath(values,"--output"),Target.valueOf(values.getOrDefault("--target","both")),unlock);
            if(run(request,System.out::println).stream().anyMatch(r->r.error()!=null))System.exit(1);
        }catch(Exception e){System.err.println("Patcher: "+message(e));System.exit(1);}
    }
    private static Path requiredPath(Map<String,String> args,String key) throws IOException {
        if(!args.containsKey(key)||args.get(key).isBlank())throw new IOException("Missing "+key);
        return Path.of(args.get(key));
    }
    private static String message(Throwable e){return Objects.toString(e.getMessage(),e.getClass().getSimpleName());}
    private static void extension(Path file,String type) throws IOException {
        String name=file.getFileName().toString().toLowerCase(Locale.ROOT);
        if(name.endsWith(".zip"))throw new IOException("Extract the ZIP first and supply the three individual .jam, .jar and .sp files.");
        if(!name.endsWith("."+type))throw new IOException("Select a ."+type+" file: "+file.getFileName());
    }
    private static Inputs validate(Request r) throws Exception {
        extension(r.jam(),"jam");extension(r.jar(),"jar");extension(r.sp(),"sp");
        if(r.unlock()&&r.target()==Target.windows)throw new IOException("Mission unlock applies only to Phone/Star.");
        var jar=Delta.read(r.jar());
        if(!Delta.hash(jar).equals(CLEAN))throw new IOException("Unsupported or patched JAR. Use the unedited SH-03A Lost_Planet.jar.");
        if(Files.size(r.jam())>16384)throw new IOException("Invalid JAM size.");
        String jam=Files.readString(r.jam(),JAM);
        var fields=new HashMap<String,String>();
        for(String line:jam.split("\\R")) {
            int split=line.indexOf('=');
            if(split>0&&fields.putIfAbsent(line.substring(0,split).trim(),line.substring(split+1).trim())!=null)
                throw new IOException("Duplicate fields in JAM.");
        }
        var expected=new Properties();
        try(var reader=Files.newBufferedReader(KIT.resolve("kit/edition.properties"))){expected.load(reader);}
        var title=fields.getOrDefault("AppName","");
        if(!"SH03A".equals(fields.get("TargetDevice"))||!"1.00.00".equals(fields.get("AppVer"))||
           !"AppMain".equals(fields.get("AppClass"))||!"92160".equals(fields.get("SPsize"))||
           !Integer.toString(jar.length).equals(fields.get("AppSize"))||
           !Delta.hash(title.getBytes(JAM)).equals(expected.getProperty("titleHash")))
            throw new IOException("Unsupported JAM or metadata does not match the clean SH-03A JAR.");
        if(Files.size(r.sp())!=92160&&Files.size(r.sp())!=92224)throw new IOException("Unsupported scratchpad size. Supply the original SH-03A .sp save.");
        byte[] sp=Delta.read(r.sp());int h=sp.length-92160;
        var bytes=ByteBuffer.wrap(sp);
        if((h==64&&bytes.order(ByteOrder.LITTLE_ENDIAN).getInt(0)!=92160)||
           bytes.order(ByteOrder.BIG_ENDIAN).getInt(h+4294)!=12345||bytes.getInt(h+4330)!=12345)
            throw new IOException("Invalid SH-03A scratchpad header or mission progress block.");
        return new Inputs(jam,jar,sp,h);
    }
    static java.util.List<Result> run(Request r,Consumer<String> log) throws Exception {
        Inputs input=validate(r);
        var root=r.output().toAbsolutePath().normalize();
        Files.createDirectories(root);
        var results=new ArrayList<Result>();
        if(r.target()!=Target.windows)results.add(build(root,"Preservation",log,p->preservation(p,input,r.unlock())));
        if(r.target()!=Target.preservation)results.add(build(root,"Windows",log,p->windows(p,input)));
        return results;
    }
    interface Step{void run(Path p) throws Exception;}
    private static Result build(Path root,String name,Consumer<String> log,Step action) {
        Path stage=null,out=null;
        try {
            log.accept("Building "+name+"...");
            stage=Files.createTempDirectory(root,".lpsh-staging-");
            action.run(stage);
            Files.writeString(stage.resolve("PATCH-REPORT.txt"),
                "Target: "+name+"\nEdition: SH-03A 1.00.00\nOriginal JAR SHA-256: "+CLEAN+"\n"+
                "Patch kit: "+Files.readString(KIT.resolve("kit/revision.txt")).strip()+"\n",StandardOpenOption.CREATE_NEW);
            for(int n=1;;n++){
                out=root.resolve(n==1?name:name+"-"+n);
                if(Files.exists(out,LinkOption.NOFOLLOW_LINKS))continue;
                try{Files.move(stage,out);break;}catch(FileAlreadyExistsException occupied){continue;}
            }
        }catch(Exception|LinkageError e){
            if(stage!=null)try{removeStage(stage);}catch(IOException x){log.accept("Could not remove temporary staging: "+stage);}
            String problem=message(e);log.accept(name+" failed: "+problem);
            return new Result(name,null,problem);
        }
        log.accept(name+" ready: "+out);
        return new Result(name,out,null);
    }
    private static void removeStage(Path p) throws IOException {
        try(var contents=Files.walk(p)){
            for(var entry:contents.sorted(Comparator.reverseOrder()).toList())Files.delete(entry);
        }
    }
    private static byte[] patched(Inputs input,String name) throws Exception {
        return Delta.apply(input.jar(),Delta.read(KIT.resolve("kit/"+name+".delta")));
    }
    private static void preservation(Path out,Inputs input,boolean unlock) throws Exception {
        for(String target:new String[]{"Phone-Star","OpenDoJa"}){
            boolean phone=target.equals("Phone-Star");
            Path root=out.resolve(target);Files.createDirectories(root.resolve("bin"));Files.createDirectories(root.resolve("sp"));
            byte[] jar=patched(input,phone?"star":"opendoja");
            byte[] save=input.sp().clone();
            if(phone&&unlock){
                var sp=ByteBuffer.wrap(save);int h=input.header();
                for(int i=0;i<MISSIONS.length;i++)sp.putInt(h+4298+4*i,MISSIONS[i]);
                sp.putInt(h+4334,MISSIONS.length);
            }
            String jam=Pattern.compile("(?m)^PackageURL\\s*=.*$").matcher(input.jam()).replaceFirst("PackageURL = Lost_Planet.jar");
            jam=Pattern.compile("(?m)^AppSize\\s*=.*$").matcher(jam).replaceFirst("AppSize = "+jar.length);
            Files.write(root.resolve("bin/Lost_Planet.jar"),jar);
            Files.writeString(root.resolve("bin/Lost_Planet.jam"),jam,JAM);
            Files.write(root.resolve("sp/Lost_Planet.sp"),save);
            if(!phone){
                copyTree(KIT.resolve("kit/opendoja"),root);
                copyTree(KIT.resolve("patch-runtime"),root.resolve("emulator-runtime"));
            }
            Files.writeString(root.resolve("README.txt"),(phone?
                "Preservation Phone/Star package. Retain the bin and sp folders. Use a compatible Star SDK or handset installation workflow.\n"+
                "Mission unlock applied: "+unlock+". Real-handset installation and networking are not verified.\n":
                "Double-click Play.cmd. On first launch, select the official OpenDoJa v0.2.6 release JAR. The launcher remembers it. You can also put that file beside Play.cmd as OpenDoJa.jar. Java is included; keep the full output folder together.\n"+
                "OpenDoJa releases: https://github.com/GrenderG/openDoJa/releases/tag/v0.2.6\n")+
                "The original multiplayer menu is visible for preservation. Network play is not supported by this package. Use the Windows build for multiplayer.\n");
        }
    }
    private static void windows(Path out,Inputs input) throws Exception {
        copyTree(KIT.resolve("kit/windows-runtime"),out);
        Path temp=Files.createDirectory(out.resolve(".conversion"));
        Path base=temp.resolve("baseline.jar"),original=temp.resolve("original.jar"),assets=out.resolve("assets");
        Files.write(base,patched(input,"baseline"));Files.write(original,input.jar());
        WindowsAssetCompiler.main(new String[]{base.toString(),KIT.resolve("kit/edited").toString(),assets.toString(),original.toString(),KIT.resolve("kit/windows-text.properties").toString()});
        for(String file:new String[]{"native-game-translations.json","native-ui.json"})
            Files.copy(KIT.resolve("kit/"+file),assets.resolve(file));
        removeStage(temp);
        var profile=out.resolve("userdata/Player1");Files.createDirectories(profile);
        Files.write(profile.resolve("original-save.sp"),input.sp());
        var bytes=ByteBuffer.wrap(input.sp());int h=input.header();
        int areas=Math.clamp(bytes.getInt(h+4334),1,8),mission=0;
        var availability=new ArrayList<Boolean>();var ranks=new ArrayList<Integer>();
        for(int a=0;a<MISSIONS.length;a++)for(int i=0;i<MISSIONS[a];i++){
            availability.add(a<areas&&i<Math.clamp(bytes.getInt(h+4298+a*4),0,MISSIONS[a]));
            ranks.add(bytes.getInt(h+4162)==12345?Math.clamp(Short.toUnsignedInt(bytes.getShort(h+4166+2*mission)),0,4):0);
            mission++;
        }
        Files.writeString(profile.resolve("progress.json"),JSON.toJson(Map.of("schemaVersion",1,"importVersion",1,
            "importedFrom","original-save.sp","sourceSaveSha256",Delta.hash(input.sp()),"missionAvailability",availability,"missionRanks",ranks)));
        var random=new SecureRandom();var alphabet="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";var identity=new StringBuilder();
        for(int i=0;i<12;i++)identity.append(alphabet.charAt(random.nextInt(alphabet.length())));
        Files.writeString(profile.resolve("config.json"),JSON.toJson(Map.of("windowsSchemaVersion",3,"playerId",identity.toString())));
        Files.writeString(out.resolve("Play.cmd"),"@echo off\r\nsetlocal\r\ncd /d \"%~dp0\"\r\nstart \"\" \"%~dp0lost-planet-windows.exe\" \"--data=%~dp0userdata\" %*\r\n");
        Files.writeString(out.resolve("SAVE-IMPORT.txt"),"Use Play.cmd to launch with this package's isolated userdata folder. Player1 has the imported mission unlocks and ranks. The original SP is backed up in userdata/Player1. Phone identity and networking credentials were not imported.\n");
    }
    private static void copyTree(Path from,Path to) throws IOException {
        try(var stream=Files.walk(from)){
            for(var p:stream.toList()){
                Path target=to.resolve(from.relativize(p));
                if(Files.isDirectory(p))Files.createDirectories(target);else Files.copy(p,target);
            }
        }
    }
    @SuppressWarnings("unchecked")
    private static void gui(){
        var window=new JFrame("Lost Planet SH Patcher — "+kitVersion());
        window.setDefaultCloseOperation(WindowConstants.EXIT_ON_CLOSE);
        var form=new JPanel(new GridLayout(0,1,4,4));
        var fields=new LinkedHashMap<String,JTextField>();
        for(String name:new String[]{"JAM","JAR","SP","Output folder"}){
            var field=new JTextField(45);fields.put(name,field);
            var row=new JPanel(new BorderLayout(8,0));row.add(new JLabel(name),BorderLayout.WEST);row.add(field);
            var browse=new JButton("Browse…");row.add(browse,BorderLayout.EAST);
            browse.addActionListener(e->{var chooser=new JFileChooser();if(name.equals("Output folder"))chooser.setFileSelectionMode(JFileChooser.DIRECTORIES_ONLY);
                if(chooser.showOpenDialog(window)==JFileChooser.APPROVE_OPTION)field.setText(chooser.getSelectedFile().getPath());});
            form.add(row);
        }
        var target=new JComboBox<>(new String[]{"Both","Preservation","Windows"});
        var unlock=new JCheckBox("Unlock all 36 missions (Phone/Star output only)");
        target.addActionListener(e->{unlock.setEnabled(target.getSelectedIndex()!=2);if(!unlock.isEnabled())unlock.setSelected(false);});
        form.add(target);form.add(unlock);
        var log=new JTextArea(10,55);log.setEditable(false);
        var start=new JButton("Build selected targets");
        var drop=new TransferHandler(){
            @Override public boolean canImport(TransferSupport info){return start.isEnabled()&&info.isDataFlavorSupported(DataFlavor.javaFileListFlavor);}
            @Override public boolean importData(TransferSupport info){
                if(!canImport(info))return false;
                try{for(var file:(java.util.List<File>)info.getTransferable().getTransferData(DataFlavor.javaFileListFlavor)){
                    String n=file.getName();int dot=n.lastIndexOf('.');
                    var field=dot<0?null:fields.get(n.substring(dot+1).toUpperCase(Locale.ROOT));
                    if(field==null)log.append("Drop individual JAM, JAR and SP files, not ZIPs.\n");else field.setText(file.getAbsolutePath());
                }return true;}catch(Exception e){log.append(message(e)+"\n");return false;}
            }
        };
        window.getRootPane().setTransferHandler(drop);log.setTransferHandler(drop);fields.values().forEach(f->f.setTransferHandler(drop));
        start.addActionListener(e->{
            try{
                for(var field:fields.values())if(field.getText().isBlank())throw new IOException("Select the three source files and an output folder.");
                var r=new Request(Path.of(fields.get("JAM").getText()),Path.of(fields.get("JAR").getText()),Path.of(fields.get("SP").getText()),
                    Path.of(fields.get("Output folder").getText()),new Target[]{Target.both,Target.preservation,Target.windows}[target.getSelectedIndex()],unlock.isSelected());
                start.setEnabled(false);
                new SwingWorker<Void,String>(){
                    @Override protected Void doInBackground(){try{Patcher.run(r,this::publish);}catch(Exception x){publish(message(x));}return null;}
                    @Override protected void process(java.util.List<String> lines){lines.forEach(line->log.append(line+"\n"));}
                    @Override protected void done(){start.setEnabled(true);}
                }.execute();
            }catch(Exception x){log.append(message(x)+"\n");}
        });
        window.add(form,BorderLayout.NORTH);window.add(new JScrollPane(log));window.add(start,BorderLayout.SOUTH);
        window.pack();window.setLocationRelativeTo(null);window.setVisible(true);
    }
}
