# RIZZISTA

RIZZISTA (called Koper before) shows KiCad schematics on PocketOS, changes the
names and values of parts, draws, checks the circuit, and makes and draws printed
circuit boards. This is release candidate 1 (1.0 RC1).

The [manual](RIZZISTA-MANUAL.md) shows how to use it.

## Contract of a change

1. In goes one action: a new name or value, or something to place, move, turn,
   connect or delete.
2. Out comes the same file in which only the items of that action differ. Every
   other byte stays as KiCad wrote it, also things that RIZZISTA does not know.
3. When something is not possible, the app says why and nothing changes. It says
   "Saved" only after the host has stored the file or handed it to the browser.

The [contract of the core](RIZZISTA-CORE.md) has the details per action.

## How it is built

| File | Task |
| --- | --- |
| `src/apps/koper/sexpr` | Reads the bracket notation, with limits on size and depth |
| `src/apps/koper/schematic` | Turns a sheet into lines, areas, dots, texts and parts, in millimetres |
| `src/apps/koper/layout` | Moves colliding names and values in the picture, and finds untidy places |
| `src/apps/koper/circuit` | Lines, pins and labels as a network; leads lines around parts |
| `src/apps/koper/parts` | Our own 33 parts, drawn the European way |
| `src/apps/koper/view` | Draws the visible part with public PocketOS calls |
| `src/apps/koper/koper` | The app: screens, buttons and touches |
| `src/apps/koper/project` | Changes in the text of the files, with undo and redo |
| `src/apps/koper/drawing.cpp` | The drawing actions of `project` |
| `src/apps/koper/erc` | The electrical check, over all sheets of a project |
| `src/apps/koper/board` | Turns a board file into layers, pads, parts and nets, in millimetres |
| `src/apps/koper/ink` | Draws shapes and letters into a mask and lays it over a picture |
| `src/apps/koper/board_view` | The picture of a board, from the front or from the back |
| `src/apps/koper/board_screen` | The screen for a board: layers, properties, tools and touches |
| `src/apps/koper/rules` | Distances and widths of a project, from its `.kicad_pro` file |
| `src/apps/koper/copper` | What touches, what is too close and what is not connected on a board |
| `src/apps/koper/router` | Finds a way for a track around everything of another net |
| `src/apps/koper/auto_route` | Draws all open connections at once, on both sides |
| `src/apps/koper/board_edit` | The drawing actions on a board, each checked before it counts |
| `src/apps/koper/packages` | Our own packages: pads and outlines of parts, made from their measures |
| `src/apps/koper/make_board` | A new board from a schematic, and a board that follows its schematic |
| `src/apps/koper/widgets` | Buttons and cards that the sheet and the board share |
| `src/apps/koper/uuid` | A new identity for each thing that is drawn |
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
- **Prove every change.** A drawing action works on a copy. The copy is read again
  and its connections are compared with those before. When anything else would
  come loose or touch, the copy is thrown away and the app says why.
- **Lines that find their way.** The router leaves a pin straight, avoids parts and
  texts, and prefers few bends and crossings. When a pin has a line already, the new
  line joins that line where it reads best, instead of going to the pin itself.
- **Own parts.** KiCad's symbols have their own licence, so RIZZISTA has a small set
  drawn for this app. Every part that a drawing already has can be placed again.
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

- **The electrical check follows KiCad 10.** Every rule was found by giving KiCad
  small drawings and comparing its answer, never by reading its code. Where KiCad
  itself depends on the order in the file, RIZZISTA says that KiCad may read the
  place in another way.
- **A board is dark.** All layers keep the same colours in both themes. The print of
  the far side and the copper inside start off, or they would hide the rest.
- **A chosen net is shown on every layer**, also on those that are off, because its
  way would have gaps otherwise.
- **A layer is a mask first.** Copper is full of shapes that overlap; in a mask they
  become one, so a half transparent layer has one colour everywhere.

- **A board change is checked before it counts.** The new text is read again and all
  distances are measured again. A change that brings a new fault is refused, with the
  name of what is in the way. A fault that was there already stays the business of the
  user, and so do connections that are still open.
- **A part takes its tracks along.** The tracks on a part that moves go, and come back
  in another way. When there is no way, the part moves and the app tells how many
  connections are open again.
- **A tap from pad to pad is enough.** The router looks for the way with 45 degree
  corners. A corner on an empty place leads it by hand.
- **Auto draws the rest.** One button draws every connection that is still open, on the
  front and the back. A track that is in the way of a later one is taken up and laid
  again, but a track of the user stays where it is. All of it is one step for undo, and
  it goes through the same check as a track by hand. What finds no way stays open, and
  the app tells how many. A person still decides where the parts stand, and that
  matters most.
- **Auto again is another drawing.** Its tracks carry a mark in their identity
  (`-8a07-` in the uuid), which KiCad leaves as it is. Pressing Auto once more, also
  after a part moved, takes up only those tracks and draws them in another way: the
  connections in another order, one side preferred, or each side with its own direction.
  A drawing that leaves more open than the present one is not shown. When there is
  nothing new the earlier ones come round again. Tracks by hand and locked ones stay.
  The version before 0.5.2 made no marks, so its tracks count as those of the user.
- **Auto gives way.** Tracks from Auto never hold a part. When they are in the way of a
  part that moves, all tracks from Auto of that net go, and the app says so; Auto draws
  them again. Tracks by hand stay, and then the part stays too.
- **Power has to come in somewhere.** The check wants a supply output on every supply. The
  part "Power flag" says that power comes in there, as PWR_FLAG does in KiCad. When a
  board is good but a net with a name has one pad only, the app mentions that.
- **A zip opens again.** Save gives a zip on claude.ai, and in a browser when more files
  changed. The app opens such a zip, and others, without unpacking.
- **No via in a pad on the surface**, because the solder would run away through it.
- **A new board is a start.** Every part stands in rows, each near what it connects to,
  with an edge around them. Moving the parts to a good place is the work of the user.
- **Own packages.** The pads come from public measures of the parts, not from the
  library of KiCad. A part whose package the app does not know gets a usual one with as
  many pins, and the app names it, so that the user looks at it before ordering.
- **The names of the nets stay.** When a board follows its schematic, a net that has the
  same pads keeps the name that the board gave it, unless the schematic has another net
  with that name.

## Known limits

About the electrical check:

- It uses the rules and the levels that KiCad gives a new project. Rules that a project
  changed in its `.kicad_pro` file, and faults that were excluded there, are not read.
- It leaves these rules to KiCad: footprints, simulation models, libraries, the grid,
  net classes, variables in a text, names of stacked pins, spaces around the name of a
  field, four lines on one dot, and a global name that is used once.
- A name with a variable in it, such as `${REVISION}`, is taken as it is written, and
  Check says that KiCad can read it in another way.
- Of two sheets with one name the names inside stay apart here; KiCad joins them. Check
  reports the double name as an error, but not what follows from it.
- Two folders with a sheet of the same name cannot be read together, because a browser
  gives files without their folder. The app then checks nothing and changes nothing.
- A ground pin that reaches GND only through another sheet can get a warning here
  that KiCad does not give.
- A line to a bus without a name is always reported, by KiCad only now and then.
- A project with more than 500,000 lines, pins, names and members of buses together is
  not checked, and the app says so. The largest KiCad demo stays far below that.
- A pin without a connection inside, in a jumper group, stays apart here; KiCad joins it.
- A drawing with more than 10,000 pins in jumper groups loses its jumpers; the sheet then
  says that not all is shown.
- The list holds 2,000 errors and 2,000 warnings, and says how many are left out.
- A name of a sheet pin that also joins a global name in a bus, and names that only
  meet through a sheet, are read in different ways by KiCad itself, depending on the
  order in the file. Of 600 drawings made at random, full of such places, 17 differ,
  and in 225 more RIZZISTA said that the place is unclear.
- Check looks at the whole project for the circuit, and at the open sheet for the
  drawing. From a sheet that was opened by itself it goes to the main sheet when that
  is among the opened files; otherwise it says that not all was checked.

About boards:

- Parts cannot go to the back, turn less than a quarter, or get another package. Texts
  and drawings on a board cannot change, and copper areas cannot be drawn or filled:
  after a change KiCad fills them with the key B, and the app says so.
- Bent tracks and pairs of tracks cannot be drawn. A via always goes through the whole
  board, and tracks are drawn on the front and the back only.
- The check knows the distances, widths and holes, parts in each other's way, the edge,
  and open connections. It does not check prints, solder mask, own rules in a
  `.kicad_dru` file, texts of copper, or the copper ring of a pad. It says "no errors"
  about what it checked, not about what a factory wants.
- A pad of a hole that has no copper ring on some layers is measured as if it had one, or
  the other way around, when its file leaves unused rings out. KiCad can then find a fault
  on such a layer that is not found here.
- With too much on a board to check, such as very many tracks on one place, nothing can be
  changed, and Check says that not all was looked at.
- On a phone on its side the buttons and the rows of layers are smaller than a finger.
- Very short tracks can get the warning "ends on nothing" in KiCad and not here, or
  the other way around. On 4 of 17 demo boards the check differs in one or two places.
- A track that is locked, and a part with a copper area, a text box or a picture of its
  own, can only be moved in KiCad.
- A new board has at most 1,000 parts. Parts with the same name are refused.
- The settings of a project come from the `.kicad_pro` file with the same name as the
  board, when it is opened together with it. Otherwise the rules of a new KiCad project
  count, and a new track is 0.5 mm wide.
- A part without pins, such as a logo, does not go to the board, except for a hole.
- Not shown, but counted on the information card: keep-out areas, tables, pictures,
  barcodes, text in frames, and drawings on the layers for solder mask and paste.
- Drawn in a simpler way, and counted there too: hatched areas have only their edge,
  dashed lines have no gaps, and cut-out letters stand there without their block.
  The openings that pads make in the solder mask are not drawn.
- A copper area is shown as KiCad last filled it. An area that was never filled is
  counted as not shown.
- A file larger than 16 MB is refused. A device with less memory can set a lower limit with
  `KOPER_MAX_MEGABYTES`; see the Tab5 below.
- A file can be made so that everything stands on one place. With 15 MB of that, one action
  takes minutes.
- A browser cannot see other files in the folder. When only the schematic is opened, Board
  makes a new board, also when there was one. On Linux the app then says that there is one.
- Tracks that lie back over themselves, left after another part moved, can get the warning
  "ends on nothing" in KiCad and not here.
- Letters are those of the system font, as wide as those of KiCad. Text in another
  font has the outlines that KiCad stored.
- On the layers inside, a via without a connection there can miss its ring in the
  file; RIZZISTA then looks only at tracks that end near its middle. The same goes for
  a pad with that setting.
- Boards made with KiCad 5 up to 10 can be read; an older file has to be saved
  in a newer KiCad first. Of a KiCad 5 board the names of the copper layers and the net
  classes in the board count, as they do in KiCad.
- Auto stops after 45 seconds and keeps what it has. Small boards are done in a second or
  two; on the large demo boards of KiCad a part of the connections stays open. It uses the
  front and the back only, and keeps the widths of the net classes, so a wide track to a
  very small pad can stay open.
- Pads that are made for the edge of the board (edge connector, castellated) need no room
  to it, as in KiCad.
- A copper figure that ties nets together (net tie) may touch the nets of its tied pads and
  no other ones.
- A track that leaves a castellated pad from its middle may go through the edge there.
- A net of a sheet can get the name with its sheet in front, where KiCad takes a shorter
  one. The connections are the same; "Update PCB from Schematic" in KiCad gives its name.
- When a pad that is not tied touches the copper of a net tie, one of the two shorts is told.
- A castellated pad without a hole, with its middle just inside the board: Check can call
  its track too close to the edge where KiCad does not.
- The rules inside a KiCad 5 board replace those of a project file beside it, as in KiCad.
- The information card of a board can cover its lower side; tap the title again.
- A part with more than 5,000 pads can only be moved in KiCad.
- A pattern for net classes that the app cannot follow is named in the list of Check.

About schematics:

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
- After a new name, the board still has the old one until it is updated: press Board in
  the app, or do "Update PCB from Schematic" in KiCad.
- A project that contains itself, or has more than 2,000 sheets or 100,000 parts
  with repeats counted, can be viewed and not changed.
- A sheet that was a project of its own before still looks like a main sheet when it
  is opened alone. From KiCad 7 on, the app says that another project keeps its own
  name. A KiCad 6 file has no trace of the other project.
- In the Linux window, the question about unsaved changes stays behind an open
  PocketOS panel, and closing while typing drops that one text.
- Footprints and other fields cannot change yet. New parts have no footprint
  in the schematic; a new board gives them a usual one.
- A dot halfway an unbroken line does not connect in KiCad 7, though it looks so. KiCad
  itself never writes that. The app then refuses to move the part on that dot.
- A name exactly where two lines cross belongs to one of them, and only KiCad knows
  which. RIZZISTA does not put it there. When a file has one, that sheet can only be
  drawn on after the name is deleted; names and values can still change.
  The same goes for a pin on that place, and for a bus name on a bus entry. A
  hierarchical label there can only be moved in KiCad. Of 182 demo sheets one has this.
- After a move or turn in a full drawing, texts can stand on a line without a message.
  Check shows them.
- A name on a very full place can still stand on something; the app says so.
- New bus lines, sheets, texts and signs for "not connected" cannot be drawn yet.
- In a full corner RIZZISTA can refuse a move that a person would still find room
  for. In the demo projects of KiCad that was about one in six moves, turns and
  mirrors at random; in the crowded project "electric" more than half.
- The names and values of our own parts can stand close to a line that is drawn
  later. The app moves them in the picture; KiCad shows them where they are.
- The size of the sheet is A4 for a new drawing.
- The screen keeps the shape it had at the start. After turning a phone the app says
  so; reload the page to use the other shape.
- A browser cannot tell whether a download really reached the disk.
- Nothing is kept between visits. A phone that closes the page to win memory loses what was
  not saved.
- Places further than 50 metres from the middle cannot be drawn on.
- Tested on Linux, in Chromium and Firefox, and in WebKitGTK, which has the engine of
  Safari. Not tested in Safari itself, on a real phone, or on a real Tab5.

## On a Tab5

RIZZISTA has not run on a real Tab5. `tools/build_koper.py tab5` builds the app, PocketOS
Core and a route from start to Auto with the compiler of the Tab5 and runs that in QEMU, at
1280 x 720 and with a limit of 1 MB for a file. It needs `RV32_CXX`, the path of
`riscv32-esp-elf-g++`, and `qemu-system-riscv32`.

| | Measured with the example |
| --- | --- |
| Memory, at most | 11 MB, of which 3.7 MB for pictures. 13 MB while a file that is too large is refused |
| Stack, at most | 8 KB. The test fails above 12 KB; the main task has 16 KB |
| Heaviest picture | 123 million instructions, when a board is made. Most take 21 to 38 million |

Other boards took, at most: pic_programmer (0.6 MB) 13 MB, complex_hierarchy (0.9 MB) 17 MB,
kit-dev (2.7 MB) 35 MB and video (5.8 MB) 66 MB. A Tab5 has about 26 MB free, so 1 MB is
a safe limit. Instructions are not time: how fast it feels, the touch screen and the SD card
have to be tried on the device. That needs a host in place of `src/koper_host`, which fills
in `files.h`.

## Tests

`koper-test` covers damaged files, all rotations and mirrors, repeated
sheets, arrows, each kind of finding, and the app with taps. With a folder it also opens every schematic in
it, for example the `demos` folder of KiCad (CC BY-SA 4.0, not included here).
It also changes and restores parts of every schematic there.
`node tests/koper/web_test.cjs` follows the route of a person in the browser, and
compares the saved file byte for byte.

`tests/koper/browsers_test.cjs webkit` or `firefox` follows a shorter route in another
browser through its WebDriver. On 26 December 2026 both passed; WebKit without two fingers,
because its driver has none.

`erc_test.cpp` has one small circuit for each electrical rule. `board_test.cpp` reads,
refuses and damages boards, and measures what is drawn.

`drawing_test.cpp` draws a known circuit in the file versions of KiCad 6, 7, 8 and 9,
tries every refusal, and draws at random. After each step it checks the
connections and the tidiness, and at the end undo must give back the first file
byte for byte.

`tests/koper/kicad_test.py` lets KiCad judge. On 25 December 2026, with KiCad 7.0.11:

- Names and values: two of every three parts of a project change, and the netlist
  must differ in exactly those. All 38 demo projects of KiCad 6.0.11 and 7.0.11.
  Values of parts with simulation data were not judged, because KiCad 7 rewrites
  those itself.
- `--move`: every part is moved, turned and mirrored; the netlist must be the
  same. The same 38 projects.
- `--add`: every sheet gets two new parts with a line; only those may be new. 36
  projects.
- `--draw 200`: new drawings made at random, up to 80 steps each; KiCad must find
  exactly the connections that RIZZISTA promised. 200 drawings.

On 26 December 2026, with KiCad 10.0.9:

- `tests/koper/kicad_erc_test.py` compares the electrical check. In 72 of 73 demo
  projects KiCad and RIZZISTA find the same faults at the same places, and the same
  nets; KiCad 10 cannot read the other one. With `--random` it makes its own drawings.
- `tests/koper/kicad_board_test.py` compares the picture of a board layer by layer.
  In 45 demo boards of KiCad 6, 7 and 10 the copper, the edge and the courtyards are the
  same but for the pixels along a side. Letters are not compared.
- The names, values, places, angles and nets of all parts and pads of those
  boards were compared with what KiCad reads: no differences.
- The example board, made by `tools/draw_example_board.py`, passes the design rules
  check of KiCad without an error and matches the example schematic.

KiCad 10.0.9 also judged the drawing of boards, on the same day:

- `tests/koper/kicad_drc_test.py` compares the check of 17 demo boards. In 13 both find
  the same faults at the same places; the other 4 differ in one or two places.
- `tests/koper/kicad_edit_test.py` changes those boards at random: tracks, vias, moves,
  turns and deletions. KiCad then finds what RIZZISTA finds, apart from the differences
  above.
- `tests/koper/kicad_auto_test.py` takes all tracks from a board, or makes a board of a
  schematic, lets Auto draw it and gives it to KiCad, which may find no new fault. The
  drawings ecc83, pic_programmer, complex_hierarchy, multichannel and StickHub were
  finished: all connections, no fault.
- `tests/koper/kicad_make_test.py` makes a board of each demo schematic. KiCad
  finds every part and every connection of the schematic on it and nothing too close.

`board_edit_test.cpp` and `make_board_test.cpp` do the same without KiCad: known tracks,
a wall to go around, changes at random with undo to the first byte, every package, and
the example from schematic to a board without a fault.

Changed schematics in the form of KiCad 8, 9 and 10 were only checked by RIZZISTA's own
tests.
