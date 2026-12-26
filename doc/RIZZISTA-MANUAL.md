# RIZZISTA manual

RIZZISTA opens, changes and draws KiCad schematics (`.kicad_sch`) and printed circuit
boards (`.kicad_pcb`). It has the same buttons in a browser, on a phone and on Linux.
Nothing is sent anywhere, and **nothing is kept: press Save before you close the page.**

## From an idea to a board

1. Press **New drawing**, type a name, and press Enter.
2. Press **Part**, choose one from the list, and tap where it goes.
3. Press **Line**. Tap one pin, then the other. The line finds its own way.
4. Tap a part to change its name or value, or to turn, mirror or delete it. Drag it to
   move it; its lines come along.
5. Give the power a way in: a **Terminal** for the two wires, and a **Power flag** on the
   plus and on the ground. The flag is only a message to the check.
6. Press **Done**, then **Check**. Tap a fault in the list to see where it is.
7. Press **Board**. Every part stands on a new board; thin lines show what belongs together.
8. Drag the parts to a good place. Where they stand matters most for a neat result.
9. Press **Auto**. Press it again for another drawing, as often as you like.
10. Press **Check**, and then **Save**.

Open the result in KiCad before you order a board: press B there to fill copper areas, look
at the packages of the parts, and run its own check.

## The buttons

| On a schematic | |
| --- | --- |
| Open | Another file, or several files together. A zip can be opened as it is |
| - + Fit | Smaller, larger, everything in view. Two fingers or the wheel work too |
| Check | Faults in the circuit and untidy places in the drawing |
| Draw | Brings Part, Line, Label and Done |
| Label | A name for a line. Lines with the same name are connected |
| Board | The board of this schematic; makes one when there is none |

| On a board | |
| --- | --- |
| Layers | Tap a layer to show or hide it |
| Flip | Looks at the board from the back |
| Draw | Brings Track, Auto, Front or Back, and Done |
| Track | Tap a pad, then where the track goes. **Swap** goes on at the other side of a pad, and **Via** makes a hole to get there |
| Front, Back | The side for the next track. The line below has the colour of that side |
| Auto | Draws what is still open. Your own tracks stay |
| Check | Distances, and connections that are still open |

**Undo** and **Redo** go through every change. Tap the title for facts about the drawing.

## Good to know

- Open the schematic, the board and the project file (`.kicad_pro`) **together**. Then the
  app uses your own distances, and sees when the board is behind the schematic.
- **Save** gives a download. With more files, or on claude.ai, it is one zip. The Linux
  program writes in the files themselves.
- When the schematic changed, press **Board**: the app offers to bring the board up to date.
- Tracks from Auto that are in the way of a part that you drag go away. Press Auto again
  afterwards. Your own tracks stay, or the app says which connections are open again.
- Turning a phone keeps the old shape. Save, then load the page again.
- "Nothing wrong found" is about connections and distances. Whether the circuit does what
  you want is for you to judge.

[All limits](RIZZISTA.md#known-limits) are in the technical document.
