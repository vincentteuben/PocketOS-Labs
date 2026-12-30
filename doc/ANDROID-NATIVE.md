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
Neverball use native guest services; STK uses the same service and FENIX
transport in the all-engine candidate. No web fallback or game data is
packaged. Real gameplay acceptance for all engines remains mandatory.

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

JDK 17, Android SDK 35, NDK 27.2.12479018 and 28.1.13356709 (STK), CMake 3.22.1, Gradle 8.9,
Python 3, Node, git and C++17.

    c++ -std=c++17 -Wall -Wextra -Werror tests/android-native/fast.cpp -o /tmp/android-fast
    /tmp/android-fast
    python3 tools/build_allinone.py test
    STK_GUEST=1 STK_ABI=arm64-v8a sh android/stk/build-code.sh
    STK_GUEST=1 STK_ABI=x86_64 sh android/stk/build-code.sh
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
  authorized asset import and actual FENIX gameplay for NEVERBALL/STK.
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
Its gameplay acceptance is pending. STK uses the original pinned native
engine with the Labs FENIX CPU adapter, an isolated SDL dummy window, and
a bounded RGB565 channel. Select your authorized STK 1.5 ZIP with a top-level
`data/` directory, including `data/stk_config.xml` and `data/supertuxkart.1.5`.
Its data is extracted and cached privately; sound and network are disabled.
The prior candidate passed the Android ARM64/x86_64 build
and emulator DOOM frame/launcher round trip. Real phone acceptance of the
guest engines and the two Arcade games remains required.


## v0.4 test candidate evidence

- The native STK guest linked its actual ARM64 and x86_64 JNI entrypoints:
  https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52746067755
- The source-verified signed APK contains four native guest engines and no
  game or web payload:
  https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52748467490/artifacts/18239988782
- The exact signed APK was SHA256-verified and retested with strict pipe
  failure handling, waiting for actual Silk page transitions:
  https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52750166478
  DOEKIE and NINJACHESS tile/launcher round trips, STK local data picker,
  STK dynamic load and safe rejection of synthetic invalid data, and actual
  DOOM RGB565 frame and launcher round trip passed. This is not a real STK
  race, Neverball level or Wolf gameplay test.
- The complete phone candidate is ready for hardware acceptance. Real Wolf,
  Neverball and STK gameplay remains pending until authorized local game
  data is supplied. RC1 is unchanged. Do not mark the sprint fully released
  on the basis of linker, launcher or synthetic loader tests alone.
