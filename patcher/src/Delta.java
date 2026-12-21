package lpsh.patcher;

import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.zip.*;

/** Entry delta: unchanged payloads come only from the verified user archive. */
final class Delta {
    private static final int LIMIT=64*1024*1024, MAGIC=0x4c504431;
    static String hash(byte[] bytes) throws NoSuchAlgorithmException {
        return HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(bytes));
    }
    static byte[] read(Path p) throws IOException {
        if (!Files.isRegularFile(p) || Files.size(p)>LIMIT) throw new IOException("Missing or oversized file: "+p.getFileName());
        return Files.readAllBytes(p);
    }
    private static boolean zip(byte[] b) {
        return b.length>=4&&b[0]=='P'&&b[1]=='K'&&b[2]==3&&b[3]==4;
    }
    static Map<String,byte[]> unzip(byte[] bytes) throws IOException {
        Map<String,byte[]> entries=new LinkedHashMap<>();
        if (!zip(bytes)) return entries;
        // Some Preservation ZIP entries use stored data descriptors. Read
        // lengths from the central directory rather than the streaming header.
        Path temp=Files.createTempFile("lpsh-delta-", ".zip");
        try {
            Files.write(temp,bytes);
            try(var archive=new ZipFile(temp.toFile())) {
            int total=0;
            for(var it=archive.entries();it.hasMoreElements();) {
                var e=it.nextElement();
                if(e.isDirectory()) continue;
                byte[] data;
                try(var in=archive.getInputStream(e)){data=in.readNBytes(LIMIT-total+1);}
                total+=data.length;
                if(total>LIMIT||entries.size()>=8192||entries.putIfAbsent(e.getName(),data)!=null)
                    throw new IOException("Invalid or oversized archive");
            }
            }
        }finally{Files.deleteIfExists(temp);}
        return entries;
    }
    private static byte[] encode(byte[] base,byte[] target) throws Exception {
        var before=unzip(base);var after=unzip(target);
        if (after.isEmpty()) throw new IOException("Expected nonempty target archive");
        var buffer=new ByteArrayOutputStream();
        try(var out=new DataOutputStream(buffer)) {
            out.writeInt(MAGIC);out.writeUTF(hash(base));out.writeInt(after.size());
            for(var item:after.entrySet()) {
                String name=item.getKey();byte[] wanted=item.getValue();byte[] had=before.get(name);
                out.writeUTF(name);
                if(Arrays.equals(had,wanted)){out.writeByte(0);continue;}
                if(had!=null&&name.endsWith(".jar")&&zip(had)&&zip(wanted)) {
                    out.writeByte(2);wanted=encode(had,wanted);
                } else out.writeByte(1);
                out.writeInt(wanted.length);out.write(wanted);
            }
        }
        return buffer.toByteArray();
    }
    static void create(Path source,Path target,Path output) throws Exception {
        byte[] base=read(source), intended=read(target), encoded=encode(base,intended);
        if(!samePayloads(intended,apply(base,encoded)))throw new IOException("Delta round-trip changed target archive payloads");
        Files.write(output,encoded,StandardOpenOption.CREATE_NEW);
    }
    private static boolean samePayloads(byte[] a,byte[] b) throws IOException {
        var first=unzip(a);var second=unzip(b);if(!first.keySet().equals(second.keySet()))return false;
        for(var e:first.entrySet()){
            byte[] other=second.get(e.getKey());
            if(!Arrays.equals(e.getValue(),other)&&
               !(e.getKey().endsWith(".jar")&&zip(e.getValue())&&zip(other)&&samePayloads(e.getValue(),other)))return false;
        }
        return true;
    }
    static byte[] apply(byte[] base,byte[] patch) throws Exception {return apply(base,patch,0);}
    private static byte[] apply(byte[] base,byte[] patch,int depth) throws Exception {
        if(depth>8)throw new IOException("Excessive delta nesting");
        var before=unzip(base);
        var buffer=new ByteArrayOutputStream();
        try(var in=new DataInputStream(new ByteArrayInputStream(patch));var zip=new ZipOutputStream(buffer)) {
            if(in.readInt()!=MAGIC||!in.readUTF().equals(hash(base)))throw new IOException("Delta does not match input archive");
            int count=in.readInt();
            if(count<1||count>8192)throw new IOException("Invalid delta entry count");
            int total=0;
            for(int i=0;i<count;i++) {
                String name=in.readUTF();int kind=in.readUnsignedByte();
                byte[] bytes;
                if(kind==0) { bytes=before.get(name);if(bytes==null)throw new IOException("Missing delta source entry"); }
                else {
                    if(kind!=1&&kind!=2)throw new IOException("Unknown delta operation");
                    int n=in.readInt();
                    if(n<0||n>LIMIT||n>in.available())throw new IOException("Invalid delta block");
                    bytes=in.readNBytes(n);
                    if(kind==2) {
                        var old=before.get(name);if(old==null)throw new IOException("Missing nested delta source");
                        bytes=apply(old,bytes,depth+1);
                    }
                }
                total+=bytes.length;if(total>LIMIT)throw new IOException("Delta output too large");
                var e=new ZipEntry(name);e.setTimeLocal(java.time.LocalDateTime.of(2000,1,1,0,0));
                zip.putNextEntry(e);zip.write(bytes);zip.closeEntry();
            }
            if(in.available()!=0)throw new IOException("Trailing delta data");
        }
        return buffer.toByteArray();
    }
}
