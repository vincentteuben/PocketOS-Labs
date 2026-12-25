# Koper

Koper (Dutch for copper) shows KiCad schematics on PocketOS. This is round 1:
looking only. It never changes a file.

## How it is built

| File | Task |
| --- | --- |
| `src/apps/koper/sexpr` | Reads the bracket notation, with limits on size and depth |
| `src/apps/koper/schematic` | Turns a sheet into lines, areas, dots, texts and parts, in millimetres |
| `src/apps/koper/layout` | Moves colliding names and values in the picture, and finds untidy places |
| `src/apps/koper/view` | Draws the visible part with public PocketOS calls |
| `src/apps/koper/koper` | The app: screens, buttons and touches |
| `src/apps/koper/files.h` | The only door to the outside; each host fills it in |
| `src/koper_host` | Virtual PocketOS device for the browser, Linux and the tests |

PocketOS Core is used unchanged, at the commit in `tools/build_koper.py`. The
app uses the public app interface and the public system font only.

## Choices

- **Own reader, no KiCad code.** KiCad is GPL and has about 1.4 million lines
  around a desktop toolkit. The file format is documented, so a small reader
  under MIT does the job and can run on a small device.
- **Neat texts.** The name or value of a part that stands on a line or another
  text moves at most 5.08 mm in the picture. The information card (tap the
  title) says how many moved.
- **Honest about gaps.** An element that the app does not know is counted and
  named on the information card, and the title bar says "Not all shown".
- **Standing text.** PocketOS draws horizontal text only. Koper turns the
  letters of the system font itself.

## Known limits

- Pictures in a schematic are not shown, only reported.
- A text that has no free place nearby stays where it is; Check reports it.
  Names and numbers of pins never move, because they belong to the symbol.
- A drawing with more than 100,000 lines or 20,000 texts is shown in part, and
  the app says so. The largest KiCad demo has 7,000 lines and 1,600 texts.
- Accented letters lose their accent. Other letters outside ASCII become a
  question mark, because the system font has no more; the app reports them.
- The page border and the title block are not drawn; the title, date and
  revision are on the information card.
- Letters are a little narrower than in KiCad, so a label can end sooner.
- Check looks at the drawing. It is not an electrical rules check.
- Tested on Linux and in Chromium. Not tested on a Tab5, other browsers, or a
  real phone.

## Tests

`koper-test` covers damaged files, all rotations and mirrors, repeated
sheets, arrows, each kind of finding, and the app with taps. With a folder it also opens every schematic in
it, for example the `demos` folder of KiCad (CC BY-SA 4.0, not included here).
`node tests/koper/web_test.cjs` follows the route of a person in the browser.
