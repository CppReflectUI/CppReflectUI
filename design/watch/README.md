# The watch: the design the example will build

`mockup.html` is the specification of the watch in `examples/watch`: twelve screens on a round face in Signal's dark theme. Open the page in a browser. It loads Barlow and Barlow Condensed from Google Fonts.

The face is 480 px across. That is an assumption until the round display is known; the layout is formulas of tokens, so another size changes one value.

## The screens

| # | Screen | State | What it shows | What it waits for |
|---|---|---|---|---|
| 1 | Watch face | Final | The time, the date, three complications, the day's activity as the ring | Nothing |
| 2 | Quick settings | Final | Six switches; the bezel moves the focus, a press switches | Nothing |
| 3 | Volume ring | Final | The volume as the ring and as the one number; the ring takes the turns of the bezel | Nothing |
| 4 | Launcher | Wireframe | Nine applications, the chosen one filled | A position bound to a state, for the zoom of the chosen tile |
| 5 | Face gallery | Wireframe | One face at a time, with the progress of its install | A page that follows the finger |
| 6 | Agenda | Wireframe | Today's entries, the next one filled | A list that keeps only the rows that fit |
| 7 | Navigation | Wireframe | The distance to the next turn, the street, the way done as the ring | A drawing surface |
| 8 | Map options | Wireframe | Three choices over the route | Nothing |
| 9 | Notification | Wireframe | One message and what can be done about it | Text of several values; layout bound to a state |
| 10 | Media player | Wireframe | The track, its progress, three controls | Layout bound to a state |
| 11 | Game | Wireframe | A falling block and a catcher that the bezel moves along the ring | A drawing surface that takes events |
| 12 | Animated face | Wireframe | Sixty marks on the ring, filled by the seconds | A drawing surface, or a ring with marks |

The first three are the first cut of the example. The others are built after it, each once the framework has the feature it waits for.

## The rules

**Tokens for everything.** Every size, space, colour, font and stroke of a face is a token of Signal or a formula of tokens. The block `.face` of the page holds them.

| What | Formula | At 480 px |
|---|---|---|
| Where text may be | the middle 70 % of the face (Signal's rule for a round display) | 336 px |
| Ring at the edge | `stroke-ring` | 16 px |
| Tile of a switch | `2 x target` | 96 px |
| Tile of the launcher | `1.5 x target` | 72 px |
| Row of a list, button | `target` | 48 px |
| Gap between tiles | `space-3` | 12 px |
| The focus | a border of `stroke-bar` in `reading` | 4 px |

- **One number first.** The time, the volume, the distance: one reading in `numeral-xl` or `numeral-l`, and nothing competes with it.
- **One loud colour.** `active` marks what is on, what is chosen, and progress.
- **The bezel is the encoder.** On a screen with switches or a list it moves the focus, and a press acts. A screen with one value (the volume, the game) takes the turns itself.
- **Square and solid.** Only the face and its rings are round.
- Every touch target is `target` (48 px) or more in both directions.

## Whose design this is

The screens are our own, drawn in Signal. A product video suggested which kinds of screen a watch has; nothing of that product is copied: no screen, face, icon, artwork or name.
