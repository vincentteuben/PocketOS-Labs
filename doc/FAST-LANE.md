# FAST LANE

Previously the Labs browser workflow compiled every game in sequence and
published one monolithic Pages site. A tiny change in GRAVITOM could wait
for Neverball or other unrelated projects. The build jobs are now selected
by changed paths and generate independently verified artifacts.

## Workflow

    sprint/<name> -> changed paths -> app FAST / WASM / browser -> candidate
                                                                     |
    main + accepted changes -> affected integration -> candidate     |
                                                                     v
                         shared Pages release lock -> verified overlay
                                 |                     |
                         stable URL unchanged     /preview/<name>/<app>/

The registry defines each app's inputs, owned top-level output paths, required
files, compiler version and URL. Shared build recipes are explicitly mapped.
Documentation-only or orchestration-only edits need no app compilation.
The main build continues to cover real cross-app shared changes; choose
`all` for a deliberate full integration test. STK's specialized stable
workflows keep their exact compiler/artifact reuse and share the Pages lock.
An explicit STK preview runs only that selected STK variant.

The publisher uses the existing Pages site, not a second paid host. It checks
candidate SHA and SHA-256 contents, downloads the exact current successful
Pages artifact, rejects symlinks/traversal, applies only the app-owned paths
and verifies that unrelated hashes and all pre-existing stable index files
are preserved. It records provenance in `fastlane-releases.json`. The app
entrypoint URLs do not change. Only trusted main publisher code gets Pages
permissions; owner-origin sprint push artifacts are eligible, fork PRs are not.
Only the small publisher is serialized; each build runs independently.
The publisher reconciles current successful candidates from the latest 100
runs, so a superseded pending publish can be recovered. During migration only,
a legacy monolithic run already in flight must finish before the first overlay
so it cannot overwrite a preview; its completion triggers reconciliation. An explicit publisher
dispatch retries publication without rebuilding. If a candidate goes stale,
or the baseline is expired/unavailable, publication fails closed.

## iPad

Stable: https://vincentteuben.github.io/PocketOS-Labs/

Example sprint `sprint/gravitom-physics`:
`https://vincentteuben.github.io/PocketOS-Labs/preview/gravitom-physics/gravitom/`
(example only; not a claim that this preview exists). A preview preserves the
stable launcher/app release. The common browser Storage methods and IndexedDB
names are isolated per sprint; preview service-worker registration is disabled.
These are cooperative isolation measures, not cross-origin security.
Preview branches must remain trusted. Delete a preview via an explicit
maintenance action, not by wiping the stable release.

Run the lightweight FAST checks locally:

    python3 -m unittest discover -s tests/fastlane -v
    node tests/fastlane/preview_storage.cjs

The Pages archive is still repackaged for every deployment (GitHub Pages is a
single static site). Candidates are retained for 30 days, actual published
baselines for up to 90 days subject to repository limits. A baseline must
remain retrievable: if not, recover the exact site before publishing again.
No paid runners or hosting are introduced.
