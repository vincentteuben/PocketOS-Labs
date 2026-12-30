package org.pocketos.labs.nativeapp;
import java.io.File;
import android.util.Log;
public final class StkService extends GuestService {
    static {
        // JNI_OnLoad must execute on SDL itself, not just its ELF dependency.
        System.loadLibrary("SDL2");
        System.loadLibrary("pocketos_stk");
        Log.i("PocketOSGuest","STK native libraries ready");
    }
    private static native int runEngine(String channel,String data,String state);
    @Override protected int execute(String channel,String data,String state){
        try {
            File root=GuestFiles.prepareStk(new File(data),new File(state));
            return runEngine(channel,root.getAbsolutePath(),state);
        }catch(Exception e){Log.e("PocketOSGuest","STK data unavailable",e);return 2;}
    }
}
