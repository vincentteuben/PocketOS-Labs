# RIZZISTA

RIZZISTA (called Koper before) shows KiCad schematics on PocketOS, and changes the
names and values of parts. This is round 2. Drawing comes in round 3.

## Contract of a change

1. In goes a part of an open schematic and a new name or value.
2. Out comes the same file in which only that name or value differs. Every other
   byte stays as KiCad wrote it, also things that RIZZISTA does not know.
3. When something is not possible, the app says why and nothing changes. It says
   "Saved" only after the host has stored the file or handed it to the browser.

## How it is built

| File | Task |
| --- | --- |
| `src/apps/koper/sexpr` | Reads the bracket notation, with limits on size and depth |
| `src/apps/koper/schematic` | Turns a sheet into lines, areas, dots, texts and parts, in millimetres |
| `src/apps/koper/layout` | Moves colliding names and values in the picture, and finds untidy places |
| `src/apps/koper/view` | Draws the visible part with public PocketOS calls |
| `src/apps/koper/koper` | The app: screens, buttons and touches |
| `src/apps/koper/project` | Changes names and values in the text of the file, with undo |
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
- **Replace letters, do not write a new file.** RIZZISTA looks up where a name or
  value stands in the file and replaces those letters only. The app never
  writes a schematic from its own model, so it cannot lose what it does not
  know.
- **One part, one name.** The units of one chip (U1A, U1B) change together, also
  across sheets. A sheet that is used more than once has a name for each use, but
  one value for all of them, with all units that belong to those parts; the app
  then says which other parts changed.
- **Where a name is.** KiCad 7 and later keep it with the part for each use of the
  sheet, KiCad 6 in a table in the first sheet.
- **Changes start from the main sheet.** KiCad 6 also keeps a value in the main
  sheet and then ignores the one in the sheet below, and units of one chip can be
  anywhere in the project. A sheet that is opened without its main sheet can be
  viewed, not changed. A file can be a main sheet when it has `sheet_instances` and
  no other opened file uses it as a sheet.
- **Rules for a name.** A letter first, a number or a question mark last, and not in
  use by another part.
- **Saving.** Linux writes a new file beside the old one and then swaps them. It
  refuses when another program changed the file in the meantime, or when the file
  is protected. A browser gives
  a download. On claude.ai a page may not offer a `.kicad_sch` file, so there the
  changed files come in a zip.
- **Standing text.** PocketOS draws horizontal text only. RIZZISTA turns the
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
- The name of a power sign cannot change, because it makes the connection.
- The text field of PocketOS takes ASCII, up to 127 letters. A longer text cannot
  be changed. An old text with other letters is offered without them (10µ as 10u);
  it only changes when the user changes it.
- After a new name, KiCad's board still has the old one until "Update PCB from
  Schematic" is done in KiCad.
- A project that contains itself, or has more than 2,000 sheets or 100,000 parts
  with repeats counted, can be viewed and not changed.
- A sheet that was a project of its own before still looks like a main sheet when it
  is opened alone. From KiCad 7 on, the app says that another project keeps its own
  name. A KiCad 6 file has no trace of the other project.
- In the Linux window, the question about unsaved changes stays behind an open
  PocketOS panel, and closing while typing drops that one text.
- Only names and values change. Footprints and other fields come later.
- A browser cannot tell whether a download really reached the disk.
- Check looks at the drawing. It is not an electrical rules check.
- Tested on Linux and in Chromium. Not tested on a Tab5, other browsers, or a
  real phone.

## Tests

`koper-test` covers damaged files, all rotations and mirrors, repeated
sheets, arrows, each kind of finding, and the app with taps. With a folder it also opens every schematic in
it, for example the `demos` folder of KiCad (CC BY-SA 4.0, not included here).
It also changes and restores parts of every schematic there.
`node tests/koper/web_test.cjs` follows the route of a person in the browser, and
compares the saved file byte for byte.

`tests/koper/kicad_test.py` lets KiCad judge. RIZZISTA changes two of every three
parts of a project, and the netlist that KiCad makes must differ in exactly those
names and values. On 25 December 2026 all 38 demo projects of KiCad 6.0.11 and
7.0.11 passed with KiCad 7.0.11. Values of parts with simulation data were not
judged there, because KiCad 7 rewrites those itself. Files of KiCad 8, 9 and 10 were
only checked by RIZZISTA's own tests.
