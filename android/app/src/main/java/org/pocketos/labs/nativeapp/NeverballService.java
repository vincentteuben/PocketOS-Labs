package org.pocketos.labs.nativeapp;
public final class NeverballService extends GuestService {
    static {System.loadLibrary("pocketos_neverball");}
    private static native int runEngine(String channel,String data,String state);
    @Override protected int execute(String channel,String data,String state){
        return runEngine(channel,data,state);
    }
}
