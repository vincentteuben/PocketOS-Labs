package org.pocketos.labs.nativeapp;
import java.io.*;
import java.util.Enumeration;
import java.util.HashSet;
import java.util.zip.*;

final class GuestFiles {
    private static final long WAD_MAX=128L*1024*1024, SHR_MAX=16L*1024*1024, NB_MAX=128L*1024*1024;
    private static final long STK_ZIP_MAX=1024L*1024*1024, STK_EXPANDED_MAX=3L*1024*1024*1024;
    private static void copy(InputStream in,File dest,long max) throws IOException {
        if(in==null)throw new IOException("File unavailable");
        try(InputStream s=in; FileOutputStream out=new FileOutputStream(dest)){
            byte[] buf=new byte[32768];long total=0;int n;
            while((n=s.read(buf))!=-1){
                if(n>max-total)throw new IOException("Game data too large");
                out.write(buf,0,n);total+=n;
            }
            out.getFD().sync();
        }
    }
    static int le(RandomAccessFile f) throws IOException {return Integer.reverseBytes(f.readInt());}
    static void validateWad(File file) throws IOException {
        try(RandomAccessFile f=new RandomAccessFile(file,"r")){
            long len=f.length();
            if(len<12||len>WAD_MAX||f.readInt()!=0x49574144)throw new IOException("Select a valid IWAD");
            int count=le(f),offset=le(f);
            if(count<=0||count>100000||offset<12||offset+16L*count>len)
                throw new IOException("Invalid WAD directory");
            f.seek(offset);
            for(int i=0;i<count;i++){
                int pos=le(f),size=le(f);f.readLong();
                if(pos<0||size<0||(long)pos+size>len)throw new IOException("Invalid WAD lump");
            }
        }
    }
    static void validateNeverball(File file) throws IOException {
        try(ZipFile archive=new ZipFile(file)){
            if(archive.size()>10000)throw new IOException("Too many Neverball archive entries");
            if(archive.getEntry("gui/title.sol")==null||archive.getEntry("sets.txt")==null)
                throw new IOException("Select the Labs base-neverball.zip");
            long total=0;
            Enumeration<? extends ZipEntry> entries=archive.entries();
            while(entries.hasMoreElements()){
                ZipEntry e=entries.nextElement();
                String name=e.getName();
                if(name.startsWith("/")||name.contains("\\")||name.contains("../")||
                   e.getSize()<0||e.getSize()>64L*1024*1024)
                    throw new IOException("Invalid Neverball archive entry");
                total+=e.getSize();if(total>512L*1024*1024)throw new IOException("Neverball assets too large");
            }
        }
    }
    private static void validateStk(ZipFile archive) throws IOException {
        if(archive.size()>50000 || archive.getEntry("data/stk_config.xml")==null ||
           archive.getEntry("data/supertuxkart.1.5")==null)
            throw new IOException("Select STK 1.5 data/ ZIP");
        long total=0;
        HashSet<String> seen=new HashSet<>();
        Enumeration<? extends ZipEntry> entries=archive.entries();
        while(entries.hasMoreElements()){
            ZipEntry e=entries.nextElement();String name=e.getName();
            if(!name.startsWith("data/")||name.contains("\\")||name.indexOf(0)>=0||
               name.length()>512||e.getSize()<0||e.getSize()>128L*1024*1024||
               !seen.add(name))throw new IOException("Invalid STK data entry");
            for(String part:name.split("/"))if(part.equals("..")||part.equals(".")||part.isEmpty())
                throw new IOException("Invalid STK data path");
            total+=e.getSize();if(total>STK_EXPANDED_MAX)throw new IOException("STK data too large");
        }
    }
    private static void removeTree(File f){
        File[] children=f.listFiles();if(children!=null)for(File c:children)removeTree(c);
        f.delete();
    }
    // Cache extracted authorized data in the isolated private STK state tree.
    // No files from the archive can escape the data/ directory.
    static File prepareStk(File zip,File state) throws IOException {
        File live=new File(state,"stk-assets"),mark=new File(live,".ready");
        String stamp=zip.length()+":"+zip.lastModified();
        if(mark.isFile()&&mark.length()<100){
            try(BufferedReader reader=new BufferedReader(new FileReader(mark))){
                if(stamp.equals(reader.readLine())&&new File(live,"data/stk_config.xml").isFile())
                    return live;
            }
        }
        File stage=new File(state,"stk-importing");
        removeTree(stage);
        if(!stage.mkdir())throw new IOException("Cannot create STK data directory");
        try(ZipFile archive=new ZipFile(zip)){
            validateStk(archive);
            String prefix=stage.getCanonicalPath()+File.separator;
            Enumeration<? extends ZipEntry> entries=archive.entries();
            while(entries.hasMoreElements()){
                ZipEntry e=entries.nextElement();File dest=new File(stage,e.getName());
                if(!dest.getCanonicalPath().startsWith(prefix))throw new IOException("Invalid STK path");
                File dir=e.isDirectory()?dest:dest.getParentFile();
                if(!dir.isDirectory()&&!dir.mkdirs())throw new IOException("Cannot create STK directory");
                if(!e.isDirectory()){
                    copy(archive.getInputStream(e),dest,e.getSize());
                    if(dest.length()!=e.getSize())throw new IOException("Incomplete STK data");
                }
            }
            if(!new File(stage,"data/stk_config.xml").isFile())throw new IOException("Invalid STK configuration");
            try(FileWriter writer=new FileWriter(new File(stage,".ready"))){writer.write(stamp);}
            removeTree(live);
            if(!stage.renameTo(live))throw new IOException("Cannot cache STK data");
            return live;
        }finally{removeTree(stage);}
    }
    static void install(InputStream data,File dest,int id) throws IOException {
        if(!dest.getParentFile().isDirectory()&&!dest.getParentFile().mkdirs())
            throw new IOException("Private data directory unavailable");
        File tmp=File.createTempFile("guest-import-",".tmp",dest.getParentFile());
        File shr=null;
        try{
            copy(data,tmp,id==1?WAD_MAX:id==2?SHR_MAX:id==3?NB_MAX:STK_ZIP_MAX);
            File candidate=tmp;
            if(id==1)validateWad(tmp);
            else if(id==3)validateNeverball(tmp);
            else if(id==4){try(ZipFile archive=new ZipFile(tmp)){validateStk(archive);}}
            else{
                boolean zip;
                try(RandomAccessFile f=new RandomAccessFile(tmp,"r")){zip=f.length()>=4&&f.readInt()==0x504b0304;}
                if(zip){
                    shr=File.createTempFile("wolf-import-",".tmp",dest.getParentFile());
                    try(ZipFile archive=new ZipFile(tmp)){
                        if(archive.size()>128)throw new IOException("Too many archive entries");
                        Enumeration<? extends ZipEntry> entries=archive.entries();
                        ZipEntry selected=null;
                        while(entries.hasMoreElements()){
                            ZipEntry e=entries.nextElement();
                            String n=e.getName().replace('\\','/');
                            if(!e.isDirectory()&&n.substring(n.lastIndexOf('/')+1).equalsIgnoreCase("W3DSW14.SHR")){
                                if(selected!=null)throw new IOException("Duplicate shareware data");
                                selected=e;
                            }
                        }
                        if(selected==null)throw new IOException("Select 1wolf14.zip or W3DSW14.SHR");
                        copy(archive.getInputStream(selected),shr,SHR_MAX);
                    }
                    candidate=shr;
                }
                if(candidate.length()<58)throw new IOException("Invalid shareware data");
            }
            // rename in the same private directory; failed imports preserve prior data.
            if(!candidate.renameTo(dest))throw new IOException("Cannot cache game data");
        }finally{tmp.delete();if(shr!=null)shr.delete();}
    }
}
