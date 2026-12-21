import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.jar.*;

/** Build-only reference adapter: namespaces change; bytecode and resources do not. */
final class ReferencePackage {
    static final Map<String,String> API=new LinkedHashMap<>();
    static {
        API.put("com/docomostar/io/ConnectionException","com/nttdocomo/io/ConnectionException");
        API.put("com/docomostar/io/HttpConnection","com/nttdocomo/io/HttpConnection");
        API.put("com/docomostar/lang/","com/nttdocomo/lang/");
        API.put("com/docomostar/media/","com/nttdocomo/ui/");
        API.put("com/docomostar/net/","com/nttdocomo/net/");
        API.put("com/docomostar/system/InterruptedOperationException","com/nttdocomo/system/InterruptedOperationException");
        API.put("com/docomostar/system/PhoneBook","com/nttdocomo/system/PhoneBook");
        API.put("com/docomostar/ui/","com/nttdocomo/ui/");
        API.put("com/docomostar/util/","com/nttdocomo/util/");
    }
    static String hash(Path path)throws Exception {
        MessageDigest digest=MessageDigest.getInstance("SHA-256");
        try(InputStream stream=Files.newInputStream(path)){byte[] buffer=new byte[65536];for(int n;(n=stream.read(buffer))>=0;)digest.update(buffer,0,n);}
        return HexFormat.of().formatHex(digest.digest());
    }
    static byte[] remap(byte[] source)throws Exception {
        ByteArrayInputStream bytes=new ByteArrayInputStream(source);DataInputStream input=new DataInputStream(bytes);
        ByteArrayOutputStream result=new ByteArrayOutputStream();DataOutputStream output=new DataOutputStream(result);
        if(input.readInt()!=0xcafebabe)throw new IOException("Invalid reference class");output.writeInt(0xcafebabe);
        output.writeShort(input.readUnsignedShort());output.writeShort(input.readUnsignedShort());
        int count=input.readUnsignedShort();output.writeShort(count);
        for(int index=1;index<count;index++){
            int tag=input.readUnsignedByte();output.writeByte(tag);
            if(tag==1){int length=input.readUnsignedShort();byte[] raw=input.readNBytes(length);if(raw.length!=length)throw new EOFException();
                String value=new String(raw,StandardCharsets.ISO_8859_1);
                for(var entry:API.entrySet())value=value.replace(entry.getKey(),entry.getValue());
                raw=value.getBytes(StandardCharsets.ISO_8859_1);if(raw.length>65535)throw new IOException("Oversized reference constant");output.writeShort(raw.length);output.write(raw);
            }else{
                int size=switch(tag){case 3,4,9,10,11,12,17,18->4;case 5,6->8;case 7,8,16,19,20->2;case 15->3;default->throw new IOException("Unknown constant-pool tag "+tag);};
                byte[] raw=input.readNBytes(size);if(raw.length!=size)throw new EOFException();output.write(raw);if(tag==5||tag==6)index++;
            }
        }
        // All class members, Code arrays, exception tables, line information and
        // other attributes are copied verbatim with unchanged pool indices.
        byte[] tail=input.readAllBytes();output.write(tail);output.flush();byte[] converted=result.toByteArray();
        if(!Arrays.equals(tail,Arrays.copyOfRange(converted,converted.length-tail.length,converted.length)))throw new IOException("Reference bytecode changed");
        return converted;
    }
    static Path prepare(Path original,Path emulator,Path directory)throws Exception {
        Path input=original.resolve("bin/Lost_Planet.jar"),sp=original.resolve("sp/Lost_Planet.sp"),jam=original.resolve("bin/Lost_Planet.jam");
        String originalHash=hash(input),spHash=hash(sp);Path bin=directory.resolve("game/bin"),scratch=directory.resolve("game/sp"),host=directory.resolve("host");
        Files.createDirectories(bin);Files.createDirectories(scratch);Files.createDirectories(host);
        Path jar=bin.resolve("Lost_Planet.jar");int classes=0;
        try(JarFile source=new JarFile(input.toFile());JarOutputStream output=new JarOutputStream(Files.newOutputStream(jar))){
            var entries=source.entries();while(entries.hasMoreElements()){
                JarEntry entry=entries.nextElement();if(entry.getName().endsWith(".SF")||entry.getName().endsWith(".RSA"))throw new IOException("Signed reference package needs separate review");
                JarEntry target=new JarEntry(entry.getName());if(entry.getTime()>=0)target.setTime(entry.getTime());output.putNextEntry(target);
                byte[] payload;try(InputStream stream=source.getInputStream(entry)){payload=stream.readAllBytes();}
                if(entry.getName().endsWith(".class")){payload=remap(payload);classes++;}output.write(payload);output.closeEntry();
            }
        }
        Files.copy(sp,scratch.resolve("Lost_Planet.sp"));Files.copy(emulator,host.resolve("opendoja-reference.jar"));
        String text=Files.readString(jam,StandardCharsets.ISO_8859_1)
            .replaceAll("(?m)^PackageURL\\s*=.*$","PackageURL = Lost_Planet.jar")
            .replaceAll("(?m)^AppSize\\s*=.*$","AppSize = "+Files.size(jar));
        Files.writeString(bin.resolve("Lost_Planet.jam"),text,StandardCharsets.ISO_8859_1);
        if(!hash(input).equals(originalHash)||!hash(sp).equals(spHash)||!hash(scratch.resolve("Lost_Planet.sp")).equals(spHash))throw new IOException("Reference package/save changed");
        Files.writeString(directory.resolve("package-verification.json"),"{\n\"originalJarSha256\":\""+originalHash+"\",\n\"adaptedJarSha256\":\""+hash(jar)+"\",\n\"originalSpSha256\":\""+spHash+"\",\n\"emulatorSha256\":\""+hash(emulator)+"\",\n\"classes\":"+classes+",\n\"constantPoolRemapOnly\":true,\n\"sdkClassesInjected\":false,\n\"gameplayHooks\":false\n}\n");
        return bin.resolve("Lost_Planet.jam");
    }
}
