# Operation TIMO — native Android candidate

    Android window / input / AudioTrack / Storage Access Framework
                             |
                  JNI (C++ device adapter)
                             |
          One pinned ALL IN ONE Core, Silk, RGB565, PCM
                             |
          HEKTA RIZZISTA RIDDIM GRAVITOM CASIBARI YUANA HELLYARD
                          DOEKIE NINJACHESS

No browser, WebView, Emscripten, WASM, or second Core. The Java Activity is
only the Android platform boundary (native Bitmap presentation, lifecycle,
input, audio device queue and file picker); all game and application code
comes from the original Labs C++ sources. The pinned checkout is read-only.
The existing web/iPad build and the production repository are unchanged.

## Candidate status

Nine original native app implementations are linked, not rewritten, including
DOEKIE and NINJACHESS from the owner's RAITH Arcade. DOOM, WOLF3D and
Neverball are native guest services; STK is still a separate build sprint. No
web fallback or game data is packaged. Completing the sprint requires native
STK integration and real gameplay acceptance for all engines.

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
file picker and all nine app interactions still need real-device acceptance.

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
- Hardware acceptance: real Silk, all thirteen actual playable tiles, resume,
  audio, touch deck and gamepad, local save/load across cold restart, offline.
- Do not merge this intermediate candidate as the complete sprint; maintain
  a single ALL IN ONE Core and keep the frozen production RC1 unchanged.

## Classic engines — second candidate

The owner reported that the first seven-app phone candidate works on his phone.
The two classic adapters reuse the pinned DoomGeneric and Intenseflow code from
Labs. Each is a separate private Android service process. The C++ transport
uses a private memory map, bounded RGB565 frames and the existing guest gamepad
mask; the Core and web builds are unchanged. Only the selected guest advances.
Game data is imported through Android's document picker and cached privately.
DOOM accepts a user IWAD; Wolf accepts W3DSW14.SHR or its 1wolf14.zip wrapper.
Neither the APK nor native build scripts fetch, embed or distribute game data.
Wolf PCM and DOOM DMX effects from user-provided data are routed through the existing 44.1 kHz stereo contract. DOOM music remains disabled; full audio parity is pending.
Neverball uses the native FENIX RGB565 CPU renderer and the operator's base ZIP.
Its gameplay acceptance is pending. STK remains pending rather than emulated
through WASM/WebView. The prior candidate passed the Android ARM64/x86_64 build
and emulator DOOM frame/launcher round trip. Real phone acceptance of the
three guest engines and the two Arcade games remains required.
