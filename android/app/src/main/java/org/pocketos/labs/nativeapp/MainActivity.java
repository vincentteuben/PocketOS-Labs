package org.pocketos.labs.nativeapp;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.content.ComponentName;
import android.content.ServiceConnection;
import android.os.IBinder;
import java.io.File;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.view.Choreographer;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.Toast;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.HashSet;

public final class MainActivity extends Activity implements Choreographer.FrameCallback {
    static { System.loadLibrary("pocketos_labs"); }
    private static native boolean nativeStart(String root, int low, int high);
    private static native boolean nativeFrame(Bitmap frame, long time);
    private static native void nativePause();
    private static native int nativeGuestId();
    private static native String nativeGuestOpen(int id);
    private static native boolean nativeGuestHasFrame(int id);
    private static native void nativeGuestClose(int id,String message);
    private static native void nativeCancel();
    private static native void nativeHome();
    private static native void nativePulse();
    private static native void nativeTouch(int id,int x,int y,int action);
    private static native void nativePad(boolean connected,int buttons,int lx,int ly,int rx,int ry,int lt,int rt);
    private static native boolean nativeKey(int hid,int text,boolean down);
    private static native void nativeKeyboard(boolean available);
    private static native int nativeAudioFrames();
    private static native int nativeAudioRate();
    private static native void nativeAudio(short[] pcm);
    private static native int nativeHektaRequest();
    private static native byte[] nativeHektaExport();
    private static native boolean nativeHektaImport(byte[] data);
    private static native void nativeHektaSaved();
    private static native boolean nativeKoperRequest();
    private static native void nativeKoperClear();
    private static native boolean nativeKoperAdd(String name,byte[] data);
    private static native void nativeKoperPublish();
    private static native int nativeKoperSaveCount();
    private static native String nativeKoperSaveName(int index);
    private static native byte[] nativeKoperSaveData(int index);
    private static native void nativeKoperFinish(boolean success,String message);

    private static final int WIDTH=1280, HEIGHT=720, MAX_FILE=8*1024*1024;
    private static final int HEKTA_OPEN=101, HEKTA_SAVE=102, KOPER_OPEN=103, KOPER_SAVE=104;
    private boolean ready,resumed,scheduled,picking;
    private int koperCount, lastGuest;
    private static final int GUEST_DOOM=105,GUEST_WOLF=106,GUEST_NEVERBALL=107,GUEST_STK=108;
    private final ServiceConnection[] guestConnections=new ServiceConnection[5];
    private boolean importingGuest;
    private File guestData(int id){return new File(getFilesDir(),id==1?"doom.iwad":id==2?"wolf.shr":id==3?"neverball-data/base.zip":"stk-data.zip");}
    private void closeGuest(int id,String message){
        ServiceConnection old=guestConnections[id];guestConnections[id]=null;
        nativeGuestClose(id,message);
        if(old!=null)try{unbindService(old);}catch(RuntimeException ignored){}
    }
    private void startGuest(int id){
        if(guestConnections[id]!=null||isFinishing()||isDestroyed())return;
        File state=new File(getFilesDir(),id==1?"doom-state":id==2?"wolf-state":id==3?"neverball-state":"stk-state");
        if(!state.isDirectory()&&!state.mkdirs()){toast("Cannot create native state");return;}
        String channel=nativeGuestOpen(id);
        if(channel==null){toast("Cannot open engine transport");return;}
        Intent intent=new Intent(this,id==1?DoomService.class:id==2?WolfService.class:id==3?NeverballService.class:StkService.class);
        intent.putExtra("channel",channel).putExtra("data",guestData(id).getAbsolutePath())
            .putExtra("state",state.getAbsolutePath());
        ServiceConnection connection=new ServiceConnection(){
            @Override public void onServiceConnected(ComponentName name,IBinder binder){}
            private void failed(){
                if(guestConnections[id]!=this)return;
                boolean played=nativeGuestHasFrame(id);
                closeGuest(id,"Engine stopped; reopen to retry");
                // Only discard the private cached copy, never the chosen source file.
                if(!played)guestData(id).delete();
                if(nativeGuestId()==id){nativeHome();toast("Native engine stopped");}
            }
            @Override public void onServiceDisconnected(ComponentName name){failed();}
            @Override public void onBindingDied(ComponentName name){failed();}
            @Override public void onNullBinding(ComponentName name){failed();}
        };
        guestConnections[id]=connection;
        try{
            if(!bindService(intent,connection,BIND_AUTO_CREATE))throw new IllegalStateException("Binding failed");
        }catch(RuntimeException e){closeGuest(id,"Engine unavailable");toast("Native engine unavailable");}
    }
    private void checkGuest(){
        int id=nativeGuestId();
        if(id==lastGuest)return;
        lastGuest=id;
        if(id<1||id>4||guestConnections[id]!=null||importingGuest)return;
        if(guestData(id).isFile()){startGuest(id);return;}
        picker(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
            .setType("*/*"),id==1?GUEST_DOOM:id==2?GUEST_WOLF:id==3?GUEST_NEVERBALL:GUEST_STK);
    }
    @Override protected void onDestroy(){
        if(ready)for(int id=1;id<=4;id++)closeGuest(id,"Select your game data");
        super.onDestroy();
    }
    private Screen screen;
    private AudioTrack audio;
    private short[] pcm;
    private int pcmOffset;
    private long writtenSamples;
    private int buttons,lx,ly,rx,ry,lt,rt;
    private boolean controller;
    private int hatButtons;
    private final HashSet<Integer> visibleFingers=new HashSet<>();

    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY|View.SYSTEM_UI_FLAG_FULLSCREEN|
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_LAYOUT_STABLE|
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        immersive();
        screen=new Screen();setContentView(screen);
        SecureRandom rng=new SecureRandom();
        int low=rng.nextInt(), high=rng.nextInt();
        if(low==0&&high==0)high=1;
        ready=nativeStart(getFilesDir().getAbsolutePath(),low,high);
        if(!ready){toast("Native Core boot failed");finish();}
    }
    private void schedule() {
        if(ready&&resumed&&!scheduled){scheduled=true;Choreographer.getInstance().postFrameCallback(this);}
    }
    private void stopFrames() {
        Choreographer.getInstance().removeFrameCallback(this);scheduled=false;
    }
    @Override protected void onResume() {
        super.onResume();resumed=true;immersive();
        if(ready){startAudio();schedule();}
    }
    @Override protected void onPause() {
        resumed=false;stopFrames();releaseInputs();stopAudio();
        if(ready)nativePause();
        super.onPause();
    }
    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if(focus)immersive();else releaseInputs();
    }
    @Override public void onBackPressed() {
        if(ready){releaseInputs();nativeHome();}else super.onBackPressed();
    }
    private void releaseInputs() {
        visibleFingers.clear();buttons=hatButtons=lx=ly=rx=ry=lt=rt=0;controller=false;
        if(ready)nativeCancel();
    }
    @Override public void doFrame(long nanos) {
        scheduled=false;
        if(!ready||!resumed)return;
        if(nativeFrame(screen.frame,nanos/1_000_000L))screen.invalidate();
        pumpAudio();
        if(!picking&&!importingGuest){checkGuest();if(!picking)checkFileRequests();}
        schedule();
    }
    // Native C++ RGB565 canvas. Android only composites the letterboxed bitmap.
    private final class Screen extends View {
        final Bitmap frame=Bitmap.createBitmap(WIDTH,HEIGHT,Bitmap.Config.RGB_565);
        final RectF area=new RectF();
        final Paint paint=new Paint();
        Screen(){super(MainActivity.this);setFocusable(true);setFocusableInTouchMode(true);requestFocus();}
        @Override protected void onSizeChanged(int w,int h,int oldW,int oldH) {
            float s=Math.min(w/(float)WIDTH,h/(float)HEIGHT);
            float left=(w-WIDTH*s)/2,top=(h-HEIGHT*s)/2;
            area.set(left,top,left+WIDTH*s,top+HEIGHT*s);
            android.util.Log.i("PocketOSLabsNative","VIEW "+area.left+" "+area.top+" "+area.width()+" "+area.height());
        }
        @Override protected void onDraw(Canvas canvas) {
            canvas.drawColor(Color.BLACK);
            paint.setFilterBitmap(false);
            canvas.drawBitmap(frame,null,area,paint);
        }
        private void event(MotionEvent e,int index,int action) {
            int id=e.getPointerId(index);
            float x=e.getX(index), y=e.getY(index);
            if(action==0){
                if(!area.contains(x,y))return;
                visibleFingers.add(id);
            }
            if(!visibleFingers.contains(id)||area.width()<=0||area.height()<=0)return;
            int px=Math.max(0,Math.min(WIDTH-1,(int)((x-area.left)*WIDTH/area.width())));
            int py=Math.max(0,Math.min(HEIGHT-1,(int)((y-area.top)*HEIGHT/area.height())));
            nativeTouch(id,px,py,action);
            if(action==2)visibleFingers.remove(id);
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            if(!ready)return true;
            int a=e.getActionMasked();
            switch(a){
                case MotionEvent.ACTION_DOWN:case MotionEvent.ACTION_POINTER_DOWN:
                    event(e,e.getActionIndex(),0);break;
                case MotionEvent.ACTION_MOVE:
                    for(int i=0;i<e.getPointerCount();i++)event(e,i,1);break;
                case MotionEvent.ACTION_UP:case MotionEvent.ACTION_POINTER_UP:
                    event(e,e.getActionIndex(),2);break;
                case MotionEvent.ACTION_CANCEL:releaseInputs();break;
            }
            return true;
        }
    }

    private void startAudio() {
        if(audio!=null)return;
        int rate=nativeAudioRate(), frames=nativeAudioFrames();
        if(rate<=0||frames<=0)return;
        try{
            int min=AudioTrack.getMinBufferSize(rate,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT);
            if(min<=0)return;
            audio=new AudioTrack.Builder().setAudioAttributes(new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setAudioFormat(new AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(rate).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
                .setTransferMode(AudioTrack.MODE_STREAM).setBufferSizeInBytes(Math.max(min,8192)).build();
            if(audio.getState()!=AudioTrack.STATE_INITIALIZED){stopAudio();return;}
            pcm=new short[frames*2];pcmOffset=pcm.length;writtenSamples=0;audio.play();
        }catch(RuntimeException e){stopAudio();}
    }
    private void pumpAudio() {
        if(audio==null||pcm==null)return;
        try{
            // Bounded non-blocking queue. The synth is advanced only for queued blocks.
            for(int i=0;i<12;i++){
                long played=Integer.toUnsignedLong(audio.getPlaybackHeadPosition());
                if(writtenSamples/2-played>=Math.max(2048,audio.getBufferSizeInFrames()))break;
                if(pcmOffset==pcm.length){nativeAudio(pcm);pcmOffset=0;}
                int n=audio.write(pcm,pcmOffset,pcm.length-pcmOffset,AudioTrack.WRITE_NON_BLOCKING);
                if(n<0){stopAudio();return;}
                if(n==0)break;
                pcmOffset+=n;writtenSamples+=n;
            }
        }catch(RuntimeException e){stopAudio();}
    }
    private void stopAudio() {
        if(audio!=null){
            try{audio.pause();audio.flush();}catch(RuntimeException ignored){}
            audio.release();audio=null;
        }
        pcm=null;
    }

    private static int button(int code) {
        switch(code){
            case KeyEvent.KEYCODE_BUTTON_A:return 1;
            case KeyEvent.KEYCODE_BUTTON_B:return 2;
            case KeyEvent.KEYCODE_BUTTON_X:return 4;
            case KeyEvent.KEYCODE_BUTTON_Y:return 8;
            case KeyEvent.KEYCODE_DPAD_UP:return 16;
            case KeyEvent.KEYCODE_DPAD_DOWN:return 32;
            case KeyEvent.KEYCODE_DPAD_LEFT:return 64;
            case KeyEvent.KEYCODE_DPAD_RIGHT:return 128;
            case KeyEvent.KEYCODE_BUTTON_L1:return 256;
            case KeyEvent.KEYCODE_BUTTON_R1:return 512;
            case KeyEvent.KEYCODE_BUTTON_START:return 1024;
            case KeyEvent.KEYCODE_BUTTON_SELECT:return 2048;
            case KeyEvent.KEYCODE_BUTTON_THUMBL:return 4096;
            case KeyEvent.KEYCODE_BUTTON_THUMBR:return 8192;
            default:return 0;
        }
    }
    private static int axis(float value){return Math.abs(value)<.2f?0:Math.round(Math.max(-1,Math.min(1,value))*32767);}
    private static int trigger(float value){return Math.round(Math.max(0,Math.min(1,value))*65535);}
    private void sendPad(){nativePad(controller,buttons|hatButtons,lx,ly,rx,ry,lt,rt);}
    @Override public boolean onGenericMotionEvent(MotionEvent e) {
        if(ready&&(e.getSource()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK&&e.getAction()==MotionEvent.ACTION_MOVE){
            controller=true;lx=axis(e.getAxisValue(MotionEvent.AXIS_X));ly=axis(-e.getAxisValue(MotionEvent.AXIS_Y));
            rx=axis(e.getAxisValue(MotionEvent.AXIS_Z));ry=axis(-e.getAxisValue(MotionEvent.AXIS_RZ));
            lt=trigger(e.getAxisValue(MotionEvent.AXIS_LTRIGGER));rt=trigger(e.getAxisValue(MotionEvent.AXIS_RTRIGGER));
            float hx=e.getAxisValue(MotionEvent.AXIS_HAT_X),hy=e.getAxisValue(MotionEvent.AXIS_HAT_Y);
            hatButtons=(hx<-.5f?64:hx>.5f?128:0)|(hy<-.5f?16:hy>.5f?32:0);
            sendPad();return true;
        }
        return super.onGenericMotionEvent(e);
    }
    private static int hid(int key) {
        if(key>=KeyEvent.KEYCODE_A&&key<=KeyEvent.KEYCODE_Z)return 4+key-KeyEvent.KEYCODE_A;
        switch(key){
            case KeyEvent.KEYCODE_ENTER:return 40;
            case KeyEvent.KEYCODE_ESCAPE:return 41;
            case KeyEvent.KEYCODE_SPACE:return 44;
            case KeyEvent.KEYCODE_MINUS:return 45;
            case KeyEvent.KEYCODE_EQUALS:return 46;
            case KeyEvent.KEYCODE_DPAD_RIGHT:return 79;
            case KeyEvent.KEYCODE_DPAD_LEFT:return 80;
            case KeyEvent.KEYCODE_DPAD_DOWN:return 81;
            case KeyEvent.KEYCODE_DPAD_UP:return 82;
            default:return 0;
        }
    }
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        if(!ready)return super.dispatchKeyEvent(e);
        int key=e.getKeyCode();boolean down=e.getAction()==KeyEvent.ACTION_DOWN;
        boolean pad=(e.getSource()&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD||
            (e.getSource()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK;
        int b=button(key);
        if(pad&&b!=0){controller=true;if(down)buttons|=b;else buttons&=~b;sendPad();return true;}
        if(key==KeyEvent.KEYCODE_F1){if(down)nativeHome();return true;}
        if(key==KeyEvent.KEYCODE_F2){if(down)nativePulse();return true;}
        int code=e.getUnicodeChar();if(code<32||code>126)code=0;
        switch(key){
            case KeyEvent.KEYCODE_DEL:code=256;break;
            case KeyEvent.KEYCODE_ENTER:code=257;break;
            case KeyEvent.KEYCODE_ESCAPE:code=258;break;
            case KeyEvent.KEYCODE_DPAD_LEFT:code=259;break;
            case KeyEvent.KEYCODE_DPAD_RIGHT:code=260;break;
        }
        if(e.getDevice()!=null&&e.getDevice().getKeyboardType()==InputDevice.KEYBOARD_TYPE_ALPHABETIC)
            nativeKeyboard(true);
        if(nativeKey(hid(key),code,down))return true;
        return super.dispatchKeyEvent(e);
    }

    private void toast(String text){Toast.makeText(this,text,Toast.LENGTH_SHORT).show();}
    private void picker(Intent intent,int code) {
        picking=true;
        try{startActivityForResult(intent,code);}
        catch(RuntimeException e){picking=false;toast("File picker unavailable");
            if(code==KOPER_SAVE)nativeKoperFinish(false,"File picker unavailable");}
    }
    private void checkFileRequests() {
        int request=nativeHektaRequest();
        if(request==1){
            picker(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("*/*"),HEKTA_OPEN);return;
        }
        if(request==2){
            picker(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE,"model.hekta"),HEKTA_SAVE);return;
        }
        if(nativeKoperRequest()){
            picker(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("*/*").putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true),KOPER_OPEN);return;
        }
        koperCount=nativeKoperSaveCount();
        if(koperCount>0)picker(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE),KOPER_SAVE);
    }
    private byte[] read(Uri uri) throws Exception {
        try(InputStream s=getContentResolver().openInputStream(uri);
            ByteArrayOutputStream out=new ByteArrayOutputStream()){
            if(s==null)throw new IllegalStateException("File unavailable");
            byte[] buf=new byte[16384];int n;
            while((n=s.read(buf))!=-1){if(out.size()+n>MAX_FILE)throw new IllegalStateException("File too large");out.write(buf,0,n);}
            return out.toByteArray();
        }
    }
    private void write(Uri uri,byte[] data) throws Exception {
        if(data==null)throw new IllegalStateException("No data");
        try(OutputStream s=getContentResolver().openOutputStream(uri,"wt")){
            if(s==null)throw new IllegalStateException("File unavailable");
            s.write(data);s.flush();
        }
    }
    private String name(Uri uri) throws Exception {
        try(Cursor c=getContentResolver().query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)){
            if(c!=null&&c.moveToFirst())return c.getString(0);
        }
        throw new IllegalStateException("Missing filename");
    }
    private Uri newDocument(Uri tree,String name) throws Exception {
        if(name==null||name.isEmpty()||name.contains("/")||name.contains("\\"))throw new IllegalStateException("Invalid filename");
        Uri folder=DocumentsContract.buildDocumentUriUsingTree(tree,DocumentsContract.getTreeDocumentId(tree));
        // Create a new copy rather than silently overwrite an existing project.
        Uri doc=DocumentsContract.createDocument(getContentResolver(),folder,"application/octet-stream",name);
        if(doc==null)throw new IllegalStateException("Cannot create "+name);
        return doc;
    }
    @Override protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);picking=false;
        if(!ready)return;
        if(result!=RESULT_OK||data==null){
            if(request==KOPER_SAVE)nativeKoperFinish(false,"Cancelled");
            if(request==GUEST_DOOM||request==GUEST_WOLF||request==GUEST_NEVERBALL||request==GUEST_STK)nativeHome();
            return;
        }
        if(request==GUEST_DOOM||request==GUEST_WOLF||request==GUEST_NEVERBALL||request==GUEST_STK){
            final int id=request==GUEST_DOOM?1:request==GUEST_WOLF?2:request==GUEST_NEVERBALL?3:4;
            final Uri uri=data.getData();
            importingGuest=true;
            new Thread(()->{
                String error=null;
                try{GuestFiles.install(getContentResolver().openInputStream(uri),guestData(id),id);}
                catch(Exception e){error=e.getMessage()==null?"Invalid game data":e.getMessage();}
                final String message=error;
                runOnUiThread(()->{
                    importingGuest=false;
                    if(isDestroyed()||isFinishing())return;
                    if(message==null){if(nativeGuestId()==id)startGuest(id);}
                    else{nativeHome();toast(message);}
                });
            },"Native data import").start();
            return;
        }
        try{
            if(request==HEKTA_OPEN){
                if(!nativeHektaImport(read(data.getData())))throw new IllegalStateException("Invalid HEKTA project");
            }else if(request==HEKTA_SAVE){
                write(data.getData(),nativeHektaExport());nativeHektaSaved();
            }else if(request==KOPER_OPEN){
                ArrayList<Uri> uris=new ArrayList<>();
                ClipData clip=data.getClipData();
                if(clip!=null)for(int i=0;i<clip.getItemCount();i++)uris.add(clip.getItemAt(i).getUri());
                else if(data.getData()!=null)uris.add(data.getData());
                ArrayList<String> names=new ArrayList<>();ArrayList<byte[]> contents=new ArrayList<>();long total=0;
                if(uris.size()>64)throw new IllegalStateException("Too many files");
                for(Uri uri:uris){
                    String n=name(uri);byte[] b=read(uri);total+=b.length;
                    if(n.isEmpty()||n.length()>255||n.contains("/")||n.contains("\\")||b.length==0||total>2L*MAX_FILE)
                        throw new IllegalStateException("Invalid project");
                    names.add(n);contents.add(b);
                }
                nativeKoperClear();
                for(int i=0;i<names.size();i++)if(!nativeKoperAdd(names.get(i),contents.get(i)))
                    throw new IllegalStateException("Project rejected");
                nativeKoperPublish();
            }else if(request==KOPER_SAVE){
                for(int i=0;i<koperCount;i++){
                    String n=nativeKoperSaveName(i);byte[] b=nativeKoperSaveData(i);
                    write(newDocument(data.getData(),n),b);
                }
                nativeKoperFinish(true,"Saved project copies");
            }
        }catch(Exception e){
            toast(e.getMessage()==null?"File operation failed":e.getMessage());
            if(request==KOPER_SAVE)nativeKoperFinish(false,"Export failed; partial copies may exist");
        }
    }
}
