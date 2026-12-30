package org.pocketos.labs.nativeapp;
public final class WolfService extends GuestService {
    static {System.loadLibrary("pocketos_wolf");}
    private static native int runEngine(String channel,String data,String state);
    @Override protected int execute(String channel,String data,String state){
        return runEngine(channel,data,state);
    }
}
