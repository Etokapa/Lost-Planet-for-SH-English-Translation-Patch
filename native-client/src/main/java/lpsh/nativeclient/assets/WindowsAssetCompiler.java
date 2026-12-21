package lpsh.nativeclient.assets;

import com.google.gson.*;
import opendoja.audio.mld.WindowsPcmCompiler;
import opendoja.g3d.*;
import javax.imageio.ImageIO;
import java.awt.image.BufferedImage;
import java.io.*;
import java.nio.*;
import java.nio.charset.*;
import java.nio.file.*;
import java.security.MessageDigest;
import java.util.*;
import java.util.zip.*;

/** Build-time conversion only. The C++ application never loads Java classes. */
public final class WindowsAssetCompiler {
    private static final Gson JSON = new GsonBuilder().setPrettyPrinting().create();
    private static final Charset CP932 = Charset.forName("windows-31j");
    private static final String TITLE_LABELS = "conpane.jar!/lp_02.gif";
    private final Path root, edited;
    private final JsonArray inventory = new JsonArray();
    private final JsonArray models = new JsonArray(), textures = new JsonArray(), sounds = new JsonArray();
    private final JsonArray animations = new JsonArray();
    private final JsonObject texts = new JsonObject();
    private WindowsAssetCompiler(Path root, Path edited) { this.root=root; this.edited=edited; }

    public static void main(String[] args) throws Exception {
        if(args.length!=5) throw new IllegalArgumentException("localized.jar edited-root output original.jar locale.properties");
        Path output=Path.of(args[2]); Files.createDirectories(output);
        WindowsAssetCompiler compiler=new WindowsAssetCompiler(output,Path.of(args[1]));
        compiler.archive(Files.readAllBytes(Path.of(args[0])), "", "localized baseline");
        compiler.partnerHud();
        compiler.downHud();
        compiler.windowsSprite("Demastered/lp_00.png","demastered-title");
        Properties locale=new Properties();
        try(var reader=Files.newBufferedReader(Path.of(args[4]), StandardCharsets.UTF_8)){locale.load(reader);}
        JsonObject strings=new JsonObject(); locale.stringPropertyNames().stream().sorted().forEach(k->strings.addProperty(k,locale.getProperty(k)));
        compiler.write("strings.json",strings); compiler.write("texts.json",compiler.texts);
        JsonObject manifest=new JsonObject(); manifest.addProperty("schemaVersion",1);
        manifest.addProperty("stage","converted-assets");manifest.addProperty("audioVersion",2);
        manifest.addProperty("originalSha256",sha(Files.readAllBytes(Path.of(args[3]))));
        manifest.addProperty("localizedSha256",sha(Files.readAllBytes(Path.of(args[0]))));
        manifest.add("assets",compiler.inventory);manifest.add("models",compiler.models);
        manifest.add("textures",compiler.textures);manifest.add("sounds",compiler.sounds);manifest.add("animations",compiler.animations);
        compiler.write("manifest.json",manifest);
        System.out.println("Windows assets: models="+compiler.models.size()+" textures="+compiler.textures.size()
                +" animations="+compiler.animations.size()+" sounds="+compiler.sounds.size()+" strings="+strings.size());
    }

    private void partnerHud() throws Exception {
        String[] names={"2P Life Bar BG.png","2P T-ENG BG.png","Green HP Bar.png","Red HP Bar.png"};
        int[] widths={90,90,66,66},heights={10,13,6,6};
        var atlas=new BufferedImage(90,35,BufferedImage.TYPE_INT_ARGB);
        var provenance=new JsonObject();int row=0;
        for(int i=0;i<names.length;i++){
            byte[] png=Files.readAllBytes(edited.resolve("Windows 2P UI").resolve(names[i]));
            BufferedImage sprite=ImageIO.read(new ByteArrayInputStream(png));
            if(sprite==null||sprite.getWidth()!=widths[i]||sprite.getHeight()!=heights[i])
                throw new IOException("Incorrect partner HUD sprite dimensions: "+names[i]);
            atlas.setRGB(0,row,widths[i],heights[i],sprite.getRGB(0,0,widths[i],heights[i],null,0,widths[i]),0,widths[i]);
            provenance.addProperty(names[i],sha(png));row+=heights[i];
        }
        ByteBuffer rgba=ByteBuffer.allocate(90*35*4);
        for(int y=0;y<35;y++)for(int x=0;x<90;x++){
            int pixel=atlas.getRGB(x,y);
            rgba.put((byte)(pixel>>16)).put((byte)(pixel>>8)).put((byte)pixel).put((byte)(pixel>>>24));
        }
        String path="textures/windows-partner-hud.rgba";save(path,rgba.array());
        var entry=new JsonObject();entry.addProperty("key","windows!/partner-hud");
        entry.addProperty("source","Edited/Windows 2P UI");entry.add("sourceSha256",provenance);
        entry.addProperty("sha256",sha(rgba.array()));entry.addProperty("file",path);
        entry.addProperty("width",90);entry.addProperty("height",35);
        entry.addProperty("logicalWidth",90);entry.addProperty("logicalHeight",35);
        textures.add(entry);
    }

    private void multiplayerLabels(byte[] rgba, int width, int height, BufferedImage logical, JsonObject item) throws Exception {
        // SceneMG draws the Online Play row from x=0 when deselected and
        // x=128 when selected. Only replace these two cells in the Windows atlas.
        String[] names={"Multiplayer Deselected.png","Multiplayer Selected.png"};
        int[] columns={0,128};
        final int row=6*15, cellWidth=118, cellHeight=15;
        if(logical.getWidth()!=246||logical.getHeight()!=256)
            throw new IOException("Unexpected logical title labels atlas dimensions");
        var provenance=new JsonObject();
        for(int i=0;i<names.length;i++){
            byte[] png=Files.readAllBytes(edited.resolve("Windows 2P UI").resolve(names[i]));
            BufferedImage sprite=ImageIO.read(new ByteArrayInputStream(png));
            if(sprite==null||sprite.getWidth()>cellWidth||sprite.getHeight()>cellHeight)
                throw new IOException("Multiplayer label does not fit its atlas cell: "+names[i]);
            int inset=(cellWidth-sprite.getWidth())/2, top=(cellHeight-sprite.getHeight())/2;
            for(int y=0;y<height;y++){
                int sy=y*logical.getHeight()/height-row;
                if(sy<0||sy>=cellHeight)continue;
                for(int x=0;x<width;x++){
                    int sx=x*logical.getWidth()/width-columns[i];
                    if(sx<0||sx>=cellWidth)continue;
                    int pixel=sx>=inset&&sx<inset+sprite.getWidth()&&sy>=top&&sy<top+sprite.getHeight()
                            ?sprite.getRGB(sx-inset,sy-top):0;
                    int p=4*(y*width+x);
                    rgba[p]=(byte)(pixel>>16);rgba[p+1]=(byte)(pixel>>8);
                    rgba[p+2]=(byte)pixel;rgba[p+3]=(byte)(pixel>>>24);
                }
            }
            provenance.addProperty(names[i],sha(png));
        }
        item.add("windowsOverlaySha256",provenance);
        item.addProperty("convertedSha256",sha(rgba));
    }

    private void downHud() throws Exception {
        windowsSprite("Windows 2P UI/Down.png","down-hud");
    }

    private void windowsSprite(String source,String name) throws Exception {
        byte[] png=Files.readAllBytes(edited.resolve(source));
        BufferedImage image=ImageIO.read(new ByteArrayInputStream(png));
        if(image==null||(name.equals("demastered-title")&&(image.getWidth()!=256||image.getHeight()!=256)))
            throw new IOException("Invalid Windows sprite: "+source);
        final int width=image.getWidth(), height=image.getHeight();
        ByteBuffer rgba=ByteBuffer.allocate(Math.multiplyExact(Math.multiplyExact(width,height),4));
        for(int y=0;y<height;y++)for(int x=0;x<width;x++){
            int pixel=image.getRGB(x,y);
            rgba.put((byte)(pixel>>16)).put((byte)(pixel>>8)).put((byte)pixel).put((byte)(pixel>>>24));
        }
        String path="textures/windows-"+name+".rgba";save(path,rgba.array());
        var entry=new JsonObject();entry.addProperty("key","windows!/"+name);
        entry.addProperty("source","Edited/"+source);
        entry.addProperty("sha256",sha(png));entry.addProperty("originalSha256",sha(png));
        entry.addProperty("convertedSha256",sha(rgba.array()));entry.addProperty("file",path);
        entry.addProperty("width",width);entry.addProperty("height",height);
        entry.addProperty("logicalWidth",width);entry.addProperty("logicalHeight",height);
        textures.add(entry);
    }

    private void archive(byte[] bytes,String prefix,String source) throws Exception {
        Path temporary=Files.createTempFile(root,"archive-",".zip");
        Files.write(temporary,bytes);
        try(var zip=new ZipFile(temporary.toFile(),CP932)){
            var entries=zip.entries();
            while(entries.hasMoreElements()){
                ZipEntry entry=entries.nextElement();
                if(entry.isDirectory())continue;
                String name=entry.getName(); if(name.contains("..")||name.startsWith("/"))throw new IOException("Unsafe asset path");
                byte[] content;try(var input=zip.getInputStream(entry)){content=input.readAllBytes();}String key=prefix+name;
                if(name.endsWith(".class"))continue;
                if(name.endsWith(".jar")){archive(content,key+"!/",source);continue;}
                String lower=name.toLowerCase(Locale.ROOT);
                String provenance=source;
                String overlay=key.replace(".jar!/","/");
                Path replacement=edited.resolve(overlay).normalize();
                byte[] original=content;
                if(lower.matches(".*\\.(bmp|gif|png|jpe?g|txt|rc|mdt)$")&&Files.isRegularFile(replacement)){
                    content=Files.readAllBytes(replacement);provenance="Edited/"+overlay;
                }
                JsonObject item=new JsonObject();item.addProperty("key",key);item.addProperty("source",provenance);
                item.addProperty("sha256",sha(content));item.addProperty("originalSha256",sha(original));
                inventory.add(item);
                String id=sha(key.getBytes(StandardCharsets.UTF_8)).substring(0,24);
                if(lower.endsWith(".mbac")){
                    try{
                        MbacModel model=MascotLoader.loadFigure(content);
                        JsonObject mesh=new JsonObject();mesh.addProperty("key",key);
                        mesh.add("vertices",JSON.toJsonTree(new MascotFigure(model).vertices()));
                        JsonArray polys=new JsonArray();
                        for(var p:model.polygons()){
                            JsonObject polygon=new JsonObject();polygon.add("indices",JSON.toJsonTree(p.indices()));
                            polygon.add("uv",JSON.toJsonTree(p.textureCoords()));polygon.addProperty("color",p.color());
                            polygon.addProperty("texture",p.textureIndex());polygon.addProperty("doubleSided",p.doubleSided());
                            polygon.addProperty("transparent",p.transparent());polygon.addProperty("patternMask",p.patternMask());
                            polygon.addProperty("blend",p.blendMode());polys.add(polygon);
                        }
                        mesh.add("polygons",polys);mesh.add("bones",JSON.toJsonTree(model.bones()));
                        mesh.add("rawVertices",JSON.toJsonTree(model.rawVertices()));
                        String path="models/"+id+".json";write(path,mesh);item.addProperty("file",path);models.add(item.deepCopy());
                    }catch(Exception error){item.addProperty("conversionError",error.toString());}
                }else if(lower.endsWith(".mtra")){
                    try{
                        var table=MascotLoader.loadActionTable(content);JsonObject result=new JsonObject();
                        result.addProperty("key",key);result.addProperty("bones",table.numBones());JsonArray actions=new JsonArray();
                        for(int action=0;action<table.numActions();action++){
                            int frames=(table.maxFrame(action)>>16)+1;JsonObject a=new JsonObject();
                            a.addProperty("frames",frames);a.addProperty("sourceFps",10);JsonArray samples=new JsonArray();
                            for(int frame=0;frame<frames;frame++){
                                float[] matrices=new float[table.numBones()*12];table.writeMatrices(action,frame<<16,matrices);
                                samples.add(JSON.toJsonTree(matrices));
                            }
                            a.add("matrices",samples);actions.add(a);
                        }
                        result.add("actions",actions);String path="animations/"+id+".json";write(path,result);
                        item.addProperty("file",path);animations.add(item.deepCopy());
                    }catch(Exception error){item.addProperty("conversionError",error.toString());}
                }else if(lower.matches(".*\\.(bmp|gif|png|jpe?g)$")){
                    BufferedImage image=ImageIO.read(new ByteArrayInputStream(content));
                    BufferedImage logical=ImageIO.read(new ByteArrayInputStream(original));
                    if(image==null||logical==null)throw new IOException("Unsupported image "+key);
                    int width=image.getWidth(),height=image.getHeight();
                    ByteBuffer rgba=ByteBuffer.allocate(Math.multiplyExact(Math.multiplyExact(width,height),4));
                    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
                        int pixel=image.getRGB(x,y);int mask=logical.getRGB(x*logical.getWidth()/width,y*logical.getHeight()/height);
                        int alpha=(pixel>>>24);if((mask>>>24)==0||(mask&0xffffff)==0xff00ff)alpha=0;
                        rgba.put((byte)(pixel>>16)).put((byte)(pixel>>8)).put((byte)pixel).put((byte)alpha);
                    }
                    if(key.equals(TITLE_LABELS))multiplayerLabels(rgba.array(),width,height,logical,item);
                    String path="textures/"+id+".rgba";save(path,rgba.array());item.addProperty("file",path);
                    item.addProperty("width",width);item.addProperty("height",height);
                    item.addProperty("logicalWidth",logical.getWidth());item.addProperty("logicalHeight",logical.getHeight());
                    textures.add(item.deepCopy());
                }else if(lower.endsWith(".mld")){
                    String soundName=Path.of(name).getFileName().toString().replaceFirst("(?i)\\.mld$","");
                    boolean music=soundName.matches("(?i)(bgm[0-9]+|title|missionclear)");
                    WindowsPcmCompiler.Result pcm;
                    try{pcm=WindowsPcmCompiler.decode(content,music,effectMilliseconds(soundName));}
                    catch(RuntimeException cause){throw new IOException("Could not convert audio "+key+": "+cause.getMessage(),cause);}
                    short[] samples=pcm.samples();
                    ByteBuffer wav=ByteBuffer.allocate(44+samples.length*2).order(ByteOrder.LITTLE_ENDIAN);
                    wav.put("RIFF".getBytes(StandardCharsets.US_ASCII)).putInt(36+samples.length*2);
                    wav.put("WAVEfmt ".getBytes(StandardCharsets.US_ASCII)).putInt(16).putShort((short)1).putShort((short)2);
                    wav.putInt(pcm.sampleRate()).putInt(pcm.sampleRate()*4).putShort((short)4).putShort((short)16);
                    wav.put("data".getBytes(StandardCharsets.US_ASCII)).putInt(samples.length*2);for(short s:samples)wav.putShort(s);
                    String path="audio/"+id+".wav";save(path,wav.array());item.addProperty("file",path);
                    item.addProperty("sampleRate",pcm.sampleRate());item.addProperty("frames",samples.length/2);
                    item.addProperty("music",music);item.addProperty("loopStartFrame",pcm.loopStartFrame());item.addProperty("loopEndFrame",pcm.loopEndFrame());
                    item.addProperty("convertedSha256",sha(wav.array()));sounds.add(item.deepCopy());
                }else{
                    String path="raw/"+id+".bin";save(path,content);item.addProperty("file",path);
                    if(lower.endsWith(".txt")||lower.endsWith(".rc"))texts.addProperty(key,new String(content,CP932));
                }
            }
        }finally{Files.deleteIfExists(temporary);}
    }
    private static int effectMilliseconds(String name) {
        return switch(name) {
            case "lp_se001_1","lp_se001_2","lp_se007","lp_se007_2","lp_se015_2","lp_se004" -> 400;
            case "lp_se003_2","lp_se011_1","lp_se024" -> 300;
            // Render the original Chryatis and Queen death effects through
            // end-of-track instead of applying the phone voice-slot budget.
            case "lp_se025" -> 4000;
            case "lp_se026" -> 10000;
            case "lp_se009","lp_se010","lp_se015_1" -> 600;
            case "lp_se013_1" -> 1200;
            case "lp_se013_2" -> 1000;
            case "lp_se014_1" -> 900;
            case "lp_se017_1" -> 700;
            case "lp_se006","lp_se015_3","lp_se017_2","lp_se023_1" -> 1600;
            case "lp_se027" -> 800;
            default -> 2000;
        };
    }
    private void save(String name,byte[] bytes)throws IOException{Path path=root.resolve(name);Files.createDirectories(path.getParent());Files.write(path,bytes);}
    private void write(String name,JsonElement json)throws IOException{save(name,JSON.toJson(json).getBytes(StandardCharsets.UTF_8));}
    private static String sha(byte[] bytes)throws Exception{return HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(bytes));}
}
