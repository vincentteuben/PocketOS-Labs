package org.pocketos.labs.nativeapp;
import java.io.*;
import java.nio.file.Files;
import java.util.zip.*;

public final class GuestFilesTest {
    private static void entry(ZipOutputStream zip,String name) throws IOException {
        zip.putNextEntry(new ZipEntry(name));zip.write(42);zip.closeEntry();
    }
    private static byte[] fixture(boolean traversal) throws IOException {
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        try(ZipOutputStream zip=new ZipOutputStream(out)){
            entry(zip,"data/stk_config.xml");
            entry(zip,"data/supertuxkart.1.5");
            entry(zip,traversal?"data/../escaped":"data/test.txt");
        }
        return out.toByteArray();
    }
    private static void remove(File f) {
        File[] children=f.listFiles();if(children!=null)for(File c:children)remove(c);
        f.delete();
    }
    public static void main(String[] args) throws Exception {
        File home=Files.createTempDirectory("stk-test").toFile();
        try{
            File zip=new File(home,"stk.zip");
            GuestFiles.install(new ByteArrayInputStream(fixture(false)),zip,4);
            File data=GuestFiles.prepareStk(zip,home);
            if(!new File(data,"data/test.txt").isFile())throw new AssertionError("Missing test payload");
            if(!data.equals(GuestFiles.prepareStk(zip,home)))throw new AssertionError("Cache missing");
            try{
                GuestFiles.install(new ByteArrayInputStream(fixture(true)),zip,4);
                throw new AssertionError("Traversal was accepted");
            }catch(IOException expected){}
            if(new File(home,"escaped").exists()||!zip.isFile())throw new AssertionError("Unsafe import");
            System.out.println("PASS STK private ZIP extraction, cache and traversal rejection");
        }finally{remove(home);}
    }
}
