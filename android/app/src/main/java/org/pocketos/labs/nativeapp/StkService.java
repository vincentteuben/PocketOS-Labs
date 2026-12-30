package org.pocketos.labs.nativeapp;
import java.io.File;
import android.util.Log;
public final class StkService extends GuestService {
    static {System.loadLibrary("pocketos_stk");}
    private static native int runEngine(String channel,String data,String state);
    @Override protected int execute(String channel,String data,String state){
        try {
            File root=GuestFiles.prepareStk(new File(data),new File(state));
            return runEngine(channel,root.getAbsolutePath(),state);
        }catch(Exception e){Log.e("PocketOSGuest","STK data unavailable",e);return 2;}
    }
}
