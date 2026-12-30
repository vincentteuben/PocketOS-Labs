#!/usr/bin/env python3
"""Exercise the actual Android Silk tiles, including the STK data picker."""
import re
import io
import zipfile
import subprocess as sp
import time

def adb(*args):return sp.check_output(["adb",*args],text=True)
def logs():return adb("logcat","-d","-s","PocketOSLabsNative","PocketOSGuest")
def wait(pattern,count=1,timeout=60):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        matches=re.findall(pattern,logs())
        if len(matches)>=count:return matches[-1]
        time.sleep(1)
    raise RuntimeError("Missing Android smoke evidence: "+pattern)

left,top,width,height=map(float,wait(r"VIEW ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+)"))
def tap(x,y):
    adb("shell","input","tap",str(round(left+x*width/1280)),str(round(top+y*height/720)))

def current():
    matches=re.findall(r"APP ([A-Z0-9_]+)",logs())
    return matches[-1] if matches else ""

def home():
    previous=len(re.findall(r"APP LAUNCHER",logs()))
    adb("shell","input","keyevent","4")
    wait(r"APP LAUNCHER",previous+1)
    # APP changes when a Silk transition starts, not when it finishes.
    time.sleep(3)

def open_tile(id,group):
    x,y,page,px,py=map(int,wait(rf"{group} TILE {id} (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+)"))
    assert x>=0 and y>=0 and page>=0
    for attempt in range(3):
        if current() not in ("","LAUNCHER"):home()
        time.sleep(2)
        print(f"Tap {id} page={page} selector=({px},{py}) tile=({x},{y}) attempt={attempt+1}",flush=True)
        if px>0 and py>0:tap(px,py);time.sleep(3)
        previous=len(re.findall(rf"APP {id}",logs()))
        tap(x,y)
        try:
            wait(rf"APP {id}",previous+1,timeout=10)
            time.sleep(2)
            return
        except RuntimeError:
            print("Current app:",current(),flush=True)
    print(logs()[-12000:],flush=True)
    raise RuntimeError("Could not activate "+id)

for id in ("DOEKIE","NINJACHESS"):
    open_tile(id,"NATIVE")
    home()
    print("PASS Android native "+id+" Silk round trip")
# STK data remains external. Confirm tile reaches its local data picker and
# cancelling returns to Silk. This deliberately does not claim racing.
open_tile("STK","GUEST")
time.sleep(2)
home()
print("PASS Android STK data picker / launcher round trip (no game data)")

# A deliberately invalid synthetic ZIP tests dynamic loading and process
# isolation without providing or reconstructing any game data.
PACKAGE="org.pocketos.labs.nativeapp"
fixture=io.BytesIO()
with zipfile.ZipFile(fixture,"w") as archive:
    archive.writestr("data/test.txt","synthetic loader fixture")
sp.run(["adb","shell",f"run-as {PACKAGE} sh -c 'cat > files/stk-data.zip'"],
       input=fixture.getvalue(),check=True)
previous=len(re.findall(r"APP LAUNCHER",logs()))
open_tile("STK","GUEST")
wait(r"STK native libraries ready")
wait(r"STK data unavailable")
wait(r"APP LAUNCHER",previous+1)
assert PACKAGE in adb("shell","ps","-A")
adb("shell","run-as",PACKAGE,"rm","-f","files/stk-data.zip")
print("PASS Android STK dynamic load, safe rejection and intact Core")
