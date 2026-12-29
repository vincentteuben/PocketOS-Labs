# HELLYARD: contract

HELLYARD is a shooting game for two players over the internet: two of four
heroes, Wrecker, Hangman, Banshee and Anvil, against each other in one of five
fields: an old refinery at dusk, a gold mill in the sun, a dry dock at night, a dead
hotel at dawn and an old town full of neon. Heroes, weapons, lines and music are our own. This page says what the game promises. It was written
before the code, together with [the drawings](../src/apps/hellyard/design.svg), and
each rule has at least one test with its number in the name.
`sh build.sh hellyard-fast` fails when a rule has no passing test.

Lengths are whole millimetres. The game takes 60 steps per second. A full turn is
65536. **Before:** each player gives one set of hands for each step: a direction to
walk (-100 to 100 on both axes), where to look, which weapon, and which buttons are down.

## The fight (`rules.h`)

| Rule | Promise |
| --- | --- |
| R1 | The same start and the same hands give the same fight, bit for bit, on every device. Whole numbers only; no clock and no other chance |
| R2 | Everybody walks equally fast in every direction: at most 130 mm in a step. Nobody ends up inside a wall or, thrown by an explosion, outside the arena. Two fighters who stand in each other are pushed apart |
| R3 | A step of 450 mm is walked up. A jump reaches a crate of 1000 mm, never one of 1500 mm |
| R4 | Armour takes half of the damage as long as there is any. Without health a fighter is out, and the other one gets one point, once |
| R5 | Who blows himself up gives the point to the other one. Your own explosion does half the damage to you |
| R6 | After 120 steps a fighter comes back with full health, at the start that is furthest from the other one. The first 60 steps nothing hurts him |
| R7 | When both hit in the same step, both hits count |
| R8 | The first with 10 points wins. After that nothing changes the score, until both ask for another fight |
| R9 | A supply that is taken comes back after 900 steps. Nothing goes over its maximum |

## The weapons

| Rule | Promise |
| --- | --- |
| W1 | Hailstorm, the shotgun: 10 pellets that spread. Deadly up close, weak far away. It never runs out |
| W2 | Rattler, the minigun: 15 bullets per second, as long as there are bullets |
| W3 | Rocket, the rocket: explodes at the first thing it meets. Damage gets less with the distance and is nothing at 4500 mm |
| W4 | Bolt, the rail gun: goes at once through fighters and barrels, up to the first wall |
| W5 | Dynamite: bounces and explodes 90 steps after the throw |
| W6 | A wall between you and an explosion protects you completely |
| W7 | A barrel that is hit explodes, and sets off the barrels next to it one after the other |
| W8 | An explosion throws fighters away from it |

## The fields (`arena.h`)

These hold for each of the five.

| Rule | Promise |
| --- | --- |
| A1 | A field is the same for both: turned half around it is itself |
| A2 | Every start, every supply and the upper floors can be reached on foot, by jumping or with a jump pad |
| A3 | No start can be seen from another start |
| A4 | No barrel, supply, pad or start stands in something else or in another one, and none floats; only the rim of a pad may lie under a container. A field that does not exist is the refinery |

## The heroes (`heroes.h`)

| Rule | Promise |
| --- | --- |
| H1 | A hero is a face, a voice and a colour, and nothing else: the same start and the same hands give the same fight, whoever fights |
| H2 | Everybody can be any of the four, and the choice is kept. The computer is always somebody else than you |
| H3 | In a fight of two, each device knows who the other one chose before the first step. Both may choose the same hero; a number that does not exist becomes one that does |
| H4 | Each hero has his own lines, for the start, for points, for dynamite at his feet and for winning, and never says one of another hero |

## The connection (`link.h`)

Both devices play the whole fight. They only send each other their hands, and
guess the hands of the other one until those arrive. A wrong guess is played again.

**Before:** something carries packets of at most 512 bytes. Packets may be late, lost, doubled or out of order.

| Rule | Promise |
| --- | --- |
| N1 | Both devices end with the same fight, bit for bit, whatever the packets go through |
| N2 | Your own hands work after 2 steps, also when the other one is an ocean away |
| N3 | With 150 ms there and back, 20 ms of wobble and 5% loss, the fight runs at full speed |
| N4 | When nothing arrives any more the fight waits, and after 5 seconds the game says so. Without a first packet it says so after 20 seconds |
| N5 | A damaged or strange packet never changes the fight and never breaks the game |
| N6 | When the two fights differ after all, or the versions differ, both players are told |
| N8 | The one who invites chooses the field, and the other one hears it with the first packet. Who does not have that field yet takes the time to load it: the fight waits, and nobody is told that the connection is gone |
| N7 | Every explosion is shown once. A guess that was wrong never shows it twice, and in a row of barrels each one is seen |

## The computer as opponent (`rival.h`)

| Rule | Promise |
| --- | --- |
| C1 | The computer uses the same hands as a player and never knows more than a player can see |
| C2 | It finds its way through the whole field, in each of the five, and never stands still for long |
| C3 | On "easy" it loses from a simple player, on "brutal" it wins from that player |

## The app (`hellyard.h`)

| Rule | Promise |
| --- | --- |
| P1 | Keys and mouse, a gamepad, and fingers each can do everything. Over a fight, a menu listens only to keys that nobody holds while fighting, and a fight of two is only left after a second yes |
| P2 | Leaving the app or the window pauses a fight against the computer. A fight between two people goes on while you are in another window or in the pause menu, and you stand still. Leaving the app ends it, and the other one is told |
| P3 | The picture never changes the fight |
| P4 | It works on every screen from 320 by 270 up to 1280 by 1280 |
| P5 | An explosion lights its surroundings, makes smoke and debris, and is gone after 6 seconds. Only its soot stays until the next fight |
| P7 | Thumbs get help: who only points roughly at the other one, and never touches the fire button, wins from "easy". It can be turned off in the pause |
| P8 | Without a mouse everything works too: arrows aim and get the help of P7, Enter shoots. A shot can not press a button of the menu after the fight |
| P6 | Sound never goes over its maximum, and stops when the game does |
| P9 | The pictures that Blender made (the sky, the refinery behind the wall, the weapons, the heroes) are checked before they are used. When something in them is missing or damaged, the game paints its own as before, and never breaks |
| P10 | Those pictures are at most 2100 kB in the game, the one of each yard at most 1000 kB. A frame has fewer triangles than without them: over the whole yard at most three quarters, and nowhere two hundred more. No other field needs more than one and a half times the triangles of the refinery |
| P11 | The refinery behind the wall is closed: nowhere a fighter can stand, high or low, does he look under it or past an end of it. The gas burns on its chimneys |
| P12 | Each weapon of Blender is as long as the painted one: it ends where its shots leave, and the left hand holds something. What moves (the pump, the barrels, the warhead) lies where it moves |
| P13 | The heroes of Blender are as big as the painted ones, part for part: who aims at what he sees hits what the rules know |
| P14 | The picture of the yard tells for which arena it was made. For any other field it is refused, and the game paints the yard itself |
| P15 | The choice of a field is kept. The field comes while the menu goes on, and a fight only begins when it is there. Without a picture, with a wrong one or with one that takes too long, the game paints the field itself; who changes his mind gets the last one he chose |

## Not promised

- The two devices talk to each other directly. Some mobile and company networks do
  not allow that. The game then says that it did not work.
- A short ID needs PeerJS, a free public service without any promise. When it is away, the
  game says so and the long codes still work. It sees the internet address of both players.
- Direct contact means that the two players can see each other's internet address.
- Both devices know the whole fight. Somebody who changes his own copy of the game can
  see where you are. Fight with people you trust.
