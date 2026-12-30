# TIMO'S ARCADE · acceptatie

30 december 2026 · [Sprintjournal](2026-12-30_raith-arcade_journal.md) · [PR #24](https://github.com/vincentteuben/PocketOS-Labs/pull/24)

Vincent gaf beide originele RAITH Arcade-ports zijn akkoord: **“Het werkt geweldig! Sprintkroon en push to main!”** Het apparaat en de precieze build van die handmatige test zijn niet gespecificeerd. Dit is eigenaaracceptatie van de twee spellen, geen afzonderlijk bewijs van fysieke Android- of iPad-acceptatie.

- Originele bron: [RAITH Arcade f1b75a0](https://github.com/vincentteuben/arcade/tree/f1b75a01b8fe6eca7ea815970cc07c3ae12173f7/src/games).
- Native ALL IN ONE FAST: **456 checks geslaagd**, met daadwerkelijke touch-input, rails repareren en afrijden, schaakzetten, HOME/PULSE en één Core-EUID.
- FAST LANE: 15 infrastructuurtests en de preview-storage-test geslaagd. [Sprint- en WebKit-run](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52735079009) en [PR-run](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52735089753) groen.
- [Labs main 8131c72](https://github.com/vincentteuben/PocketOS-Labs/commit/8131c720747cd6d573d3d078327834d97425e997) gemerged; [main-integratie](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52736105323) groen. Het gepubliceerde [release-manifest](https://vincentteuben.github.io/PocketOS-Labs/fastlane-releases.json) bevestigde deze SHA op de [stabiele ALL IN ONE-route](https://vincentteuben.github.io/PocketOS-Labs/allinone/).
- De onafhankelijke [Android-kandidaat PR #25](https://github.com/vincentteuben/PocketOS-Labs/pull/25) heeft een [geslaagde NDK/APK- en emulatorrun](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52736500934) met [APK-artefact](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52736500934/artifacts/18234303799). De Android-sprint is afzonderlijk en niet als volledige release gemerged. Fysieke acceptatie van die specifieke APK is niet vastgesteld.

RC1 blijft ongewijzigd. Geen nieuwe afhankelijkheden of betaalde infrastructuur. Deze afsluitende journalcommit bevat uitsluitend de kroon en documentatie.
