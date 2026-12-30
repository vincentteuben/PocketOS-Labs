package org.pocketos.labs.nativeapp;

import android.app.Service;
import android.content.Intent;
import android.os.Binder;
import android.os.IBinder;
import android.os.Process;
import android.util.Log;

// A guest's native globals and exit() never share the Core process.
public abstract class GuestService extends Service {
    private boolean started;
    protected abstract int execute(String channel,String data,String state);
    @Override public IBinder onBind(Intent intent) {
        if(!started){
            started=true;
            String channel=intent.getStringExtra("channel");
            String data=intent.getStringExtra("data");
            String state=intent.getStringExtra("state");
            new Thread(()->{
                try {Log.i("PocketOSGuest","Engine returned "+execute(channel,data,state));}
                catch(Throwable e){Log.e("PocketOSGuest","Engine failed",e);}
                finally{Process.killProcess(Process.myPid());}
            },"Native guest").start();
        }
        return new Binder();
    }
    @Override public void onDestroy(){
        super.onDestroy();
        Process.killProcess(Process.myPid());
    }
}
