# PocketOS Labs — FAST LANE

**ONE OS — ONE STYLE — EVERY DEVICE.** Labs is independent of the frozen
production PocketOS RC1. Never modify production repositories, pinned Core,
Contracts, ATUM or RAITH to accommodate a Labs experiment. Use the existing
PocketOS contracts, Silk launcher, PocketGUI and FENIX/RASTA/KEHMRA as intended.

## Mandatory sprint workflow

1. Start one experiment from Labs main in `sprint/<lowercase-hyphen-name>`.
   Keep one project per branch; keep changes within its owned files. Use the
   registry in `tools/fastlane/registry.py` for dependencies, browser output
   ownership and permanent URLs. New apps register a recipe and link there
   rather than editing the DOOM entry page just to add a catalog link.
2. Run its local FAST gate first (for instance `sh build.sh gravitom-fast`).
   Keep tests deterministic and quick. Run
   `python3 -m unittest discover -s tests/fastlane -v` and
   `node tests/fastlane/preview_storage.cjs` for release-infrastructure changes.
   Never compile unrelated experiments merely to iterate on one project.
3. Push the sprint branch. FAST LANE selects affected apps, then runs their
   own native tests, WASM build and existing browser acceptance. Each app has
   its own artifact. Unchanged apps are never rebuilt for that sprint.
   A genuinely shared input may select multiple affected apps.
4. The trusted main publisher overlays a verified artifact onto the current
   Pages baseline under the `labs-pages-release` lock. Preview path:
   `/PocketOS-Labs/preview/<sprint>/<app>/` (DOOM uses the preview root).
   Verify the exact deployed SHA in `fastlane-releases.json`; share the real
   preview URL only after a successful deploy. iPad testing does not require
   merging a sprint to main. WebKit is automated acceptance, not physical iPad.
5. After maintainers accept the sprint, merge to Labs main. Changed apps
   get their integration gates; retained apps keep their published bytes and
   URLs. Full integration is explicit via the FAST LANE manual target `all`,
   not a mandatory rebuild on every push. Specialist STK main-release
   workflows remain independent. Do not modify their pinned engines casually.
6. Never delete or rename stable Pages routes, wipe unrelated app content, or
   publish a stale/unverified build. If the last actual Pages artifact is
   missing or expired, fail closed; restore a verified baseline first.
   Preview storage keys/DB names are namespaced, but previews share an origin
   and are **not a security sandbox**; only Vincent's repository-owned sprint
   runs may deploy previews. Never add untrusted preview scripts.
7. No charges: public standard GitHub-hosted runners and the existing free
   GitHub Pages site only. No paid runners, hosting, new services or resource
   upgrades. Do not broaden workflows for unrelated tests.
8. Keep English comments, concise functions, ASCII banners when useful,
   user settings near the top, helpers above main, `//` comments, and
   PocketOS design conventions. Preserve third-party source and licenses.
   Report actual evidence, including pending CI, hardware and limitations.

See [FAST LANE architecture](doc/FAST-LANE.md).
