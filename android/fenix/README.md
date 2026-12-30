# Android native Neverball build spike

This separate target is for compiling the existing pinned Labs Neverball/FENIX
engine as ARM64 machine code. It does not modify the accepted Core, the browser
builds, or the classic Android APK. The dependencies are pinned and code-only;
the original game data is not downloaded or published as part of this target.

- C++ FENIX CPU adapter with the established RGB565 guest channel.
- SDL2 dummy video driver; no EGL, GL context or JavaScript rendering.
- Native SDL_ttf/FreeType, JPEG and PNG dependencies.
- Silent audio backend as in the existing FENIX Labs build.
- Package fetch disabled, operator-provided base ZIP expected.

This is a compile spike, not a released port. After the cross-build passes,
integrate the guest service, data import and touch controls in the APK, test
the emulator and a real Android device, and enable the x86-64 ABI. The STK
native engine and its larger set of dependencies still need their own port.
