# RIZZISTA: contract of the core

For everyone who puts a screen on top of it. The core is the folder
`src/apps/koper` without the screens: `koper.*`, `view.*`, `board_screen.*`,
`board_view.*`, `ink.*` and `widgets.*`. It knows files, circuits and millimetres. It
knows nothing about screens, fingers, colours or PocketOS, except the widths of the
letters in the PocketOS system font.

```
 host files -> files.h -> Project -> text -> Schematic -> what a screen draws
                             ^                   |
                             |                   +-> Circuit: what a finger means
     place, move, turn, draw line, undo
```

## Promises for every action

An action is a function of `Project` (`project.h`) that changes something.

- **Before:** `first` is the main sheet of the project and `here` the sheet that is
  open. Both files can be read through `files.h` or were given with `offer()`.
  `closed( first.file )` tells whether changes are possible at all.
- **After, done:** the function returns an empty text. `read()` gives the new file,
  one step was added for `undo()`, and what could be done again is gone.
  Read the sheet again: numbers of parts and places in the file (`source`)
  from before the action are old.
- **After, refused:** the function returns a sentence for the user, in English.
  Nothing changed, not one byte.
- **Always:** what is connected is what KiCad finds: things connect at the ends of a
  line, only a name connects halfway, and only a bus entry connects to a bus.
- **Always:** the changed file can be read by RIZZISTA. Every item that the action
  does not name keeps its bytes. Connections change only as in the table.

## Actions

| Action | What it changes | Connections |
| --- | --- | --- |
| `change` | Name or value of a part, with all its units | None |
| `place_part` | New part at a place, with the next free name, and its drawing in the file. `index` is its number, always the last | A pin connects to what it stands on. A part with two pins on one line comes to stand in that line |
| `move_part` | Moves a part; its lines, labels and signs go along. By nothing: no step | None, except that a loose pin connects to what it lands on, and a loose part can come to stand in a line |
| `turn_part` | A quarter to the left, or a mirror image left to right. Names on its pins turn to where they read well | None |
| `remove_part` | Takes away a part and its "not connected" signs. Lines stay | Only the pins of the part are gone |
| `draw_line` | New line between two places. A pin that has a line already can be joined anywhere on that line. Refused on a bus, and when the two are connected already | The two nets become one |
| `remove_line` | One line up to the next pin, dot or label | May fall apart there |
| `put_label` | Name on a line or a pin. Refused where lines cross | Lines with the same name connect |
| `rename_label`, `remove_label` | That label only. `source` must be of a local or global label | As the names say |
| `undo` | Back to the exact bytes before the last action; returns what to tell the user | As before |
| `redo` | The exact bytes again, until a new action | As before |

`remark()` can have a sentence after `change`, `place_part` and `put_label`, for example
that a part on another sheet changed too, or that there was little room for a name.

Two things joined on purpose, such as a line from +5V to GND, are allowed: judging
that is for the electrical check. It does not call that a fault either, just as KiCad;
it does tell when a line has two names.

## Actions on a board

An action is a function of `BoardEdit` (`board_edit.h`). It works on a `Desk`: one state
of a board with its text, its copper and its faults, which never changes.

- **Before:** the desk has the text that `Project::read()` gives for that file. For any
  other text the action is refused.
- **After, done:** an empty text. `desk()` is the new state, the project has the same
  text, and there is one step more for `undo( file )`. `remark()` can tell what else
  the user has to know.
- **After, refused:** a sentence for the user. Nothing changed.
- **Always:** no fault in the new state that was not in the old one, except open
  connections, loose ends and copper areas that have to be filled again. Only
  `catch_up()` may bring other faults, because the schematic asks for that.

| Action | What it changes |
| --- | --- |
| `draw_track` | Tracks from one place to another on one layer, around everything of another net |
| `draw_all` | All tracks and vias that `AutoRoute` found, in one step |
| `place_via` | A hole through the board, on copper of its own net |
| `move_part`, `turn_part` | A part, with the tracks that hang on it. Tracks from Auto that are in the way go |
| `remove_run` | A track up to the next pad, via or junction |
| `remove_via`, `remove_part` | That one; tracks stay |
| `resize` | A board whose edge is a plain rectangle; the corner at the left top stays |
| `catch_up` | What `follow_schematic()` says is needed |

Each board has its own steps back, and the sheets have theirs together: `undo()` without a
name is for the sheets. After `undo( file )` or `redo( file )` the old desk and its
`BoardEdit` are of no use; open a new desk with the text of `read()`.

`AutoRoute` (`auto_route.h`) looks for a way for every open connection of a desk and changes
nothing itself. A screen calls `go_on( seconds )` until it returns false, can show
`tracks()` and `vias()` meanwhile, and may `stop()`; then `draw_all()` puts the result in the
file. `made`, `total` and `skipped` count connections.

`netlist_of()` reads a project, `make_board()` turns that into the text of a new board, and
`follow_schematic()` compares it with a board. `grip_at()` says what a finger means,
`run_of()` which tracks belong together, and `Copper::airwires()` what is still open.

## What a screen can ask

- **To draw:** `Schematic::load()` gives `areas`, `lines`, `dots` and `texts` in
  millimetres, each with a role instead of a colour. `tidy_texts()` moves texts that
  collide, in the picture only.
- **For an inspector:** `Schematic::symbols` has for each part `reference`, `value`,
  `library`, `description`, `footprint`, `units`, `dnp` and `pins` with number, name
  and electrical type. Changing a footprint is not possible yet.
- **For a parts list:** `Project::choices()` gives our own parts first and then those
  that the sheet has already.
- **For a finger:** `Circuit::line_at()` finds the line below a place,
  `Circuit::terminals` has all pins and labels, `Circuit::run()` the pieces that belong
  to one line, and `on_grid()` the nearest place on the grid of 1.27 mm.
- **For buttons:** `can_undo()`, `can_redo()`, `unsaved()`, `changed()`.
- **For problems in the drawing:** `check()` gives a list with places.
- **For faults in the circuit:** `electrical_check( project, first )` gives errors and
  warnings with their sheet and place, all nets, the sheets that are missing, and in
  `problem` why nothing could be checked. It changes nothing. When `missing` or
  `problem` is not empty, a screen may not say that all is good.
- **For a board:** `Board::load()` gives layers with strokes, filled areas and texts, and the
  holes, pads, parts, nets and edge, all in millimetres. It returns a reason when it
  cannot read the file, and `not_shown` counts what it left out; a screen has to tell
  that. `pad_at()`, `track_at()`, `area_at()` and `part_at()` say what a finger means.

## Example

```cpp
Project project;
project.offer( "lamp.kicad_sch", Project::empty_sheet() );

Schematic sheet;
std::string text;
project.read( "lamp.kicad_sch", text );
sheet.load( text );
const Place here{ "lamp.kicad_sch", "/" + sheet.uuid };

int lamp = -1, battery = -1;
project.place_part( here, here, "RIZZISTA:Lamp", { 40 * GRID, 40 * GRID }, lamp );
project.place_part( here, here, "RIZZISTA:Battery", { 20 * GRID, 40 * GRID }, battery );

project.read( "lamp.kicad_sch", text );
sheet.load( text, here.path );
const auto pin = [&]( int part, size_t number ) { return knot( sheet.symbols[size_t( part )].pins[number].end ); };
const auto problem = project.draw_line( here, here, pin( battery, 0 ), pin( lamp, 0 ) );
if ( !problem.empty() ) tell_the_user( problem );
```

## Limits

One user and one thread. A sheet up to the limits in `walk.h` and `sexpr.h`. Every
action reads the sheet again. In KiCad's demo project "video" (189 parts, 8 files)
moving and turning took 19 ms on average, reading back and checking included, on
a cloud computer. The numbers for a Tab5 are in [RIZZISTA](RIZZISTA.md), measured
without the device.

A host with little memory builds with `-DKOPER_MAX_MEGABYTES=1`, and lets go of the desk
of a board when its screen closes. `host_keeps()` in `files.h` tells the app that a file
exists which it was not given.
