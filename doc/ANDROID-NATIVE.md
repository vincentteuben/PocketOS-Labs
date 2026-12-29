# Operation TIMO — native Android candidate

    Android window / input / AudioTrack / Storage Access Framework
                             |
                  JNI (C++ device adapter)
                             |
          One pinned ALL IN ONE Core, Silk, RGB565, PCM
                             |
          HEKTA RIZZISTA RIDDIM GRAVITOM CASIBARI YUANA HELLYARD

No browser, WebView, Emscripten, WASM, or second Core. The Java Activity is
only the Android platform boundary (native Bitmap presentation, lifecycle,
input, audio device queue and file picker); all game and application code
comes from the original Labs C++ sources. The pinned checkout is read-only.
The existing web/iPad build and the production repository are unchanged.

## Candidate status

Seven existing native app implementations are linked, not rewritten.
The four independent engine tiles (DOOM, WOLF3D, NEVERBALL and STK) explicitly
say "Native engine port pending" in this candidate. No web fallback and no
game data are packaged. Do not mark the complete ALL IN ONE Android sprint
finished before those engines have native integration and tests.

The Android bridge provides a fixed 1280x720 RGB565 display with aspect-fit,
multitouch, a C++ Touch Deck for CASIBARI/GRAVITOM/YUANA (D toggles it),
HELLYARD's own native controls, gamepad contract, foreground PCM16 audio,
and app-private bounded atomic writes for the existing save slots.
HEKTA supports Android document picker open/save; RIZZISTA selects files and
exports copies into a chosen directory. Android Back or F1 goes HOME, F2
opens PULSE; the existing Silk edge gestures remain available.
No network or microphone permissions. HELLYARD peer transport and RIDDIM
microphone capture are not connected in this first candidate. Storage and
audio are foreground only; physical tablet timing/UX, controller coverage,
file picker and all seven app interactions still need real-device acceptance.

## Build and evidence

JDK 17, Android SDK 35, NDK 27.2.12479018, CMake 3.22.1, Gradle 8.9,
Python 3, Node, git and C++17.

    c++ -std=c++17 -Wall -Wextra -Werror tests/android-native/fast.cpp -o /tmp/android-fast
    /tmp/android-fast
    python3 tools/build_allinone.py test
    python3 android/prepare.py
    cd android
    gradle --no-daemon :app:assembleDebug

The separate public standard GitHub runner builds ARM64 and x86_64 into a
single debug APK, verifies signature/native libraries, forbids WASM/web/game
data payloads, and requires a real emulator Silk boot before artifact upload.
It does not publish to Pages or require a paid runner. Debug signing keys
may differ between runners; uninstalling a mismatched signed app deletes
private save data. Back up before replacing.

## Remaining acceptance

- Native engine adapters and authorized local file imports for DOOM/WOLF3D,
  native FENIX engine/asset integration for NEVERBALL/STK.
- Hardware acceptance: real Silk, all eleven actual playable tiles, resume,
  audio, touch deck and gamepad, local save/load across cold restart, offline.
- Do not merge this intermediate candidate as the complete sprint; maintain
  a single ALL IN ONE Core and keep the frozen production RC1 unchanged.
