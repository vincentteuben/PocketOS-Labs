# Native STK / FENIX compile spike

The Labs STK source is pinned to its existing 1.5 source port. This experiment
uses its own Android NDK build recipe, installs the existing Labs software
renderer overlay in a disposable checkout, verifies the dependency source
archive SHA-256, and deliberately leaves game data out. Mesa's optional Vulkan
driver is not built. The existing pinned C++ Core is not touched.

A successful link is only a build milestone. The isolated service entrypoint,
data directory, Android SDL lifecycle, native PocketOS gamepad, RGB565
presentation and actual races still need device acceptance before this can
join the ALL IN ONE APK. Do not redistribute the upstream game separately.
