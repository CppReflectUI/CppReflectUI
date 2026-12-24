# Changelog

## Unreleased

- `crui::bind(&row::field)`: a field of a row may be a `crui::length`, as the value of a state may, so a row says how wide a part of it is
- LVGL v9.6.1 in place of v9.6.0. It fixes [four security advisories](https://github.com/lvgl/lvgl/releases/tag/v9.6.1); the one that reached a build of ours is a read of one byte past a JPEG in memory, with `CPPREFLECTUI_JPEG`. A project that sets `CPPREFLECTUI_LVGL_REF` to v9.6.0 moves it too
- `examples/watch` on the ESP32-S3 board joins a new network at once, also while it still tries to join another that is out of reach: before, the radio refused the new one and the watch needed a restart. It tries a network again after a pause that grows from one second to a minute, and says whether the network was not found or refused the password
- `examples/watch` on the ESP32-S3 board reads the battery from the power chip, and the face says when it charges
- `crui::keeper` (`<crui/keep.hpp>`): settings that outlive a restart. A struct of states is read from the program's own store at the start, and what changed is written once it rests. The member names are the keys. A number says what it may be in its type, `crui::state_between<crui::counter, 0, 100>`, and what a store holds outside that range is not taken
- `examples/watch`: everything the wearer sets comes back after a restart: the volume, the quick settings, the alarm, the timer, the glasses of water of the day and the size of the street names. A kept alarm rings without its page having been opened. On the ESP32-S3 board LIGHT sets the panel's brightness, PHONE ends and allows the link to the phone, the player goes on with the song and the second where it was, paused, the button BOOT is the press of the bezel, and the dice start from the chip's noise
- `examples/watch`: what nothing has measured shows `--` in place of an invented number: the steps, the battery, and the time until a time server or the phone tells it
- `examples/watch`: the face shows how warm it is and what the sky does in place of a pulse that nothing measures, and a press opens the weather. Until a platform has told the weather, the face and the weather's screen say so and show no number
- `examples/watch`: while a song, the timer or the stopwatch runs, the face shows a tile for each in place of its numbers, and a press opens that screen; a paused song keeps its tile for five minutes
- `crui::encoder`: a press goes to no hidden widget. The focus moves on to the next one that can be seen, and without one the press is lost
- `crui::shown`: a new page that takes the focus gives it to its first widget that is not hidden, and is shown from its top wherever that widget lies
- `CPPREFLECTUI_PAGE_MEMORY`: the block of a page counts the texts that follow a state and the styles for a part or a state, so that a page of many buttons fits it
- `examples/watch`: a Wi-Fi network is joined on the watch. WI-FI in the quick settings lists the networks around it, and a password is typed with groups of letters, two taps each. The ESP32-S3 board keeps the five networks it joined last and joins the strongest it hears; the network it kept before moves into that list
- `examples/watch`: on the ESP32-S3 board the player plays the MP3 files of the card's `music` folder, decoded with micro-mp3, and shows their title, artist and time. A swipe to the side is the next or the previous track, and the bezel is the volume, which the ring shows. A ring or a chime pauses the song and it goes on. The board's FAT reads long file names in UTF-8. Without music the page says so. `tools/board_music.py` sends songs to the card in the watch over USB
- `examples/watch`: the time of day over a long message lies on a ground as wide as the face, so no scrolled text shows beside it
- `examples/watch` on the ESP32-S3 board takes the time of day from a time server over Wi-Fi too, so the clock runs with no phone near. The time zone comes from the iPhone or from the weather's answer, and is kept for the next start
- **Every text of a mounted tree must be readable, or the program does not compile.** The compiler compares each text with its ground, in the program's theme and in each state that a style names, and refuses a contrast under 4.5 to 1 (3 to 1 for an icon). What it cannot tell, such as a text over a picture, needs a statement: `crui::text_ground(colour)` or `crui::contrast_unchecked<"why">` in the `.style`. What to do in a program: name its themes once, `template <> inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;`, in the header that every file with a tree includes. A tree on a display with a theme that is not named breaks a contract of `crui::mount`. The settings key `rules.unreadable_text` turns the check off. See [Text that can be read](docs/contrast.md). The new names are `crui::text_ground`, `crui::contrast_unchecked`, `crui::themes_of` and `crui::display_themes`
- `crui::display` starts LVGL's own theme with a darker blue, `#1565c0`, and a darker red, `#c62828`: white text on LVGL's `#2196f3` is a contrast of 3.1
- `<crui/crui.hpp>` no longer includes `<memory>` and `<functional>`: a program that used them without including them adds the line. A file with the core alone compiles about a tenth faster
- `crui::navigator` (`<crui/navigator.hpp>`): the screen a program shows and the ones it goes back to. `nav.go(s)`, `nav.back()`, `nav.home()`, `nav.replace(s)` and `nav.close(s)` move in the history, and nothing sets the screen, so every screen has a way back. `crui::shown(nav, {.back = crui::swipe_from("bottom", tok.layout.edge)}, ...)` shows it, with one gesture that goes back from every screen and that no page can take; without it the program does not compile. `.on_left` of an arm or of `crui::page_of` runs when the screen leaves the history. `<crui/all.hpp>` includes the new header. See [Screens with a way back](docs/navigation.md) and `examples/navigation`
- `examples/watch`: its screens are a `crui::navigator`. A closed message no longer comes back from under the quick settings, and the torch goes out whenever its screen is left. A message that arrives over the lit torch leaves it lit, and goes back to it. The swipe up from the bottom edge goes back from every screen: from the launcher to the face, and from a message to the screen it came over
- `crui::collage` also takes its pictures as children: `crui::collage({...}, crui::image({.inner_align = "tile", .src = crui::bind(ground)}), crui::image({.src = crui::bind(tile), .x = -128 * crui::px}))`. A picture takes `.src` (`crui::bind` of a `crui::pixels`), `.x`, `.y`, `.hidden` and `.inner_align = "tile"`; anything else is a compile error. No image widget is made, and a change of a followed state or `changed()` of a picture draws the collage again. See [The pictures as its children](docs/images.md#the-pictures-as-its-children)
- `examples/watch`: a finger that stays still on the map opens a menu: HERE, NORTH, ROUTE and the size of the street names (as drawn, half as large again or twice as large, kept in flash on the board). The navigation has a way back to the map, and one tap on the map does nothing
- `crui::collage` (`<crui/collage.hpp>`): pictures laid in one collage that is placed, sized and turned together, such as the tiles of a map. The program fills a `crui::collage_pictures<N>` with `put`, `put_repeated` and `hide`, and `crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = ..., .y = ...}, pictures)` is a child that paints the widget holding it and follows those states. `<crui/all.hpp>` includes the new header. See [Pictures in one collage](docs/images.md#pictures-in-one-collage). The new names are `crui::collage`, `crui::collage_pictures` and `crui::collage_options`
- A settings file has a new section, `hardware`: `data_cache` states the chip's data cache, and `crui::collage` then copies a turned collage in strips that fit it. It changes speed and never what is drawn
- `crui::copy_turned` widens the colours of a 16-bit picture as LVGL draws them: on a display of 24 or 32 bits a copy at its own size now has the same pixels as `crui::image`.
- `crui::painted` (`<crui/painted.hpp>`): a part of the screen whose pixels the program computes as LVGL draws it. `crui::painted(&paint, pan, heading)` is a child that paints the widget holding it, a line at a time, under the other children, and again when a state it names changes; `crui::copy_turned` copies a `crui::pixels` into a line, placed, sized and turned. `<crui/all.hpp>` includes the new header. See [A sheet the program paints](docs/images.md#a-sheet-the-program-paints)
- `crui::touch` (`<crui/touch.hpp>`): a touch panel that knows two fingers. A host numbers them (`panel.press(0, at)`, `panel.move(1, to)`, `panel.release(0)`), and a chip that numbers nothing hands its whole report in any order (`panel.seen(points)`). For LVGL it is one pointer that never jumps when a finger lands or lifts, so taps, scrolls, swipes and drags of one finger go on unchanged; a second finger ends a `crui::hold`, and the release clicks nothing. `crui::dragged` takes `.scale` and `.turn` beside `.x` and `.y`: `crui::with_pinch(zoom, low, high)` sizes a state of the new unit `crui::scale` (LVGL's count, 256 is the thing's own size) by how far apart the fingers went, `crui::with_twist(heading)` turns a state of an angle with the line between them, and the two directions move so that what is under each finger stays under it. A program with a `crui::pointer` is unchanged. `<crui/all.hpp>` includes the new header. See [Two fingers](docs/gestures.md#two-fingers) and [A touch panel with two fingers](docs/input.md#a-touch-panel-with-two-fingers)
- `examples/platform/sdl_window.hpp` and `examples/watch` on the ESP32-S3 board feed a `crui::touch`: Option-drag and the trackpad on the desk, the chip's own report on the board; `tools/board_screen.py` moves two fingers with `pinch:`.
- `examples/watch`: the bezel changes the map's zoom both ways. On the ESP32-S3 board a finger that slides along the rim of the round face turns the bezel, for every page that takes turns
- `examples/watch`: the map carries less: its credit is the short form along the bottom of the round face, and the time of day and the zoom are dark on the map's own ground, in one place
- `examples/watch`: a double tap brings the map a zoom nearer, one tap brings it back to the wearer's place, and a finger that stays still on it opens the navigation; one tap on the map no longer opens the navigation
- `examples/watch`: a finger moves the map. The page owns the centre of the view, a tile keeps its picture while the view passes over it, and a platform fills the slots that came into view once the map rests
- `examples/watch`: MAP opens a map, nine pictures of 256 px (`crui::pixels`) that a platform fills with the tiles around a place, with a dot at the place and the credit of the source; a tap opens the navigation. On the ESP32-S3 board the tiles come from OpenStreetMap over Wi-Fi and are decoded into external memory
- `crui::pixels` (`<crui/pixels.hpp>`): a picture whose pixels arrive while the program runs, such as a map tile, a camera frame or a chart. `constinit crui::pixel_room<256, 256> room;` holds the bytes in the display's own form and `constinit crui::pixels tile{room};` is the picture over them; an image follows it with `.src = crui::bind(tile)`, the program writes with `put`, `fill`, `row` or `rows`, and `changed()` draws it again. Nothing is allocated. See [Images](docs/images.md)
- `CPPREFLECTUI_PAGE_MEMORY` (off by default): each page of `crui::shown` is built in a block of its own, which the compiler sizes from the page's tree, so that pages that come and go leave no holes in LVGL's heap. No screen changes. See [Page memory](docs/page-memory.md)
- A display hands its panel whole frames: `crui::kept_frames_for<screen> room;` and `display.keep_frames(room);`, with a panel that takes them (`crui::whole_frame_panel`, called with `crui::drawn_lines`). LVGL still draws in a band; the display keeps the bands in a frame of its own and calls the panel once a frame, so a panel with a scan pulse sends a frame in step with it and nothing that moves is seen torn. Two frames take turns, so the panel may send one while the next is drawn. `crui::kept_frames_for<screen>` and `crui::pictures_for<screen>` take the size of a room from the type of the screen's frame or band, so it is written once.
- Pages slide as pictures of themselves on a display that was given room for them: `crui::pictures_for<screen> room;` and `display.slide_with(room);`, with a panel that shows pictures (`crui::picture_panel`). For the time of a slide of a `crui::shown` that fills the screen, the display hands the panel a picture of each page and where it stands, and LVGL draws nothing. No tree changes. See [Slide pages as pictures](docs/application.md#slide-pages-as-pictures)
- `examples/watch`: the agenda, opened from the launcher. Three days of eight entries each are shown through a window of six kept rows (`crui::each_visible`); a turn or a finger moves the list (`crui::dragged`), and a swipe to the side changes the day.
- `examples/watch` is sized for the panel of 1.75 inches of the board it will run on: a touch target of 9 mm is 94 px there (it was 116 px for the panel of 1.43 inches), and the small text sizes follow. The code of the screens did not change: every size is a token of `design/tokens.json`.
- `examples/watch`: a finger drags the grid of the launcher freely (`crui::dragged`), and the grid comes to rest on the nearest tile, a few tiles further after a flick. A swipe down from the top edge still leads back to the face
- `crui::dragged` (`<crui/gesture.hpp>`): states follow the finger while it is down on a widget. `co_await crui::dragged(grid, {.x = crui::against_finger(pan, first, last)})` keeps each state between two limits, leaves a press within 10 px a tap, and gives the speed the finger left with, so that `crui::animate` settles the state from there. See [Swipes, holds and drags](docs/gestures.md#drag)
- `crui::each_visible(list, {.at = crui::bind(pan), .row_size = 48 * px, .rows = 6}, row)` shows a long list in a window: it keeps the widgets of the rows the window shows, and a row that comes in takes the widgets of one that left. The list stands where a state of a length says, so `crui::animate` moves it. See [Lists](docs/lists.md#show-a-long-list-in-a-window) and `examples/long_list`
- The watch has a page of its own, [A watch on a round display](docs/watch.md): its screens, the one state that holds the screen, the pages and the launcher, with the code of the example. The status page lists it under what works today, and the roadmap's "A watch: every screen" is in development
- `crui::scenario` and `crui::track` (`<crui/scenario.hpp>`): a test of a program as its user meets it. A scenario is a task whose steps and expectations carry sentences and are said line by line; a track follows a widget on the screen and says how far it moved, whether it ever turned round and its longest step. `crui::play` runs one on a clock the test moves, and `tools/scenario_report.py` makes a Markdown report of the lines, from a host run or a device's console. See [Scenarios](docs/scenarios.md)
- Fixed: a page of `crui::shown` (`crui::page_of<ui>`, or a tree named in an arm) made the program store its whole tree, most of it empty slots: 0.5 to 6.8 MB of zeros for each page of the watch in an image for the ESP32-S3. A page now keeps one byte to be known by, and the watch's image there went from 12.6 MB to 0.6 MB
- Fixed: an animation along a curve that goes far past its end (`crui::bezier{0.5, 10, 0.5, 10}`) over a long way overflowed LVGL's 32 bits; the way a curve may take now follows how far the curve goes, for a widget's property too. A state that grew past 32 bits between making a move and waiting for it is refused, not cut
- `crui::animate(state, to, time, ease)` moves a state of one whole number from the value it has, and what follows the state follows the move. See [Animation](docs/animation.md#a-state-that-moves)
- A position, a size and a style value follow a state: `.x`, `.y`, `.width` and `.height` take `crui::bind` of a state of a length (`crui::state left{10 * px};`), and a value of a widget's own style takes `crui::bind` of a state of what it holds (`.style = crui::style({.transform_scale = crui::bind(zoom)})`). See [State and bindings](docs/state.md)
- `examples/watch`: the first three screens of a watch on a round display of 466 px (the face, quick settings, a volume ring), built from the mock-up in `design/watch` and turned by a `crui::encoder`; a launcher of thirty-five applications on a grid larger than the face, moved by a turn or a swipe with `crui::animate` on its two states, each tile placed and sized by a binding; and four applications left by a swipe down: navigation, the options of the route, a message and a media player. See [its readme](examples/watch/README.md)
- Fixed: a page of `crui::shown` that leaves no longer takes the turns of a `crui::encoder` while the next page slides in
- `crui::encoder` (`<crui/encoder.hpp>`): a rotary encoder as an object of the program. A turn moves the focus and a press clicks or edits the focused widget; a widget with the new handler `.on_turned`, or one a task waits on with `crui::turned`, gets the turns as a `crui::counter`. See [A rotary encoder](docs/encoder.md).
- The microcontroller build has a size budget: the nightly run reads the flash, the static RAM and the heap of the Cortex-M4 slice, and its distance to the same screen in plain C, and fails when one grows past its limit in bytes. See [Targets](docs/targets.md).
- The roadmap has a milestone 1.0: what a product team needs before it ships on a microcontroller. The page [Stability and versions](docs/stability.md) says what may change until then and what the project promises from 1.0.
- 0.3 is now a rotary encoder, a size budget for the microcontroller build and the first screens of a watch on a round display. Child node kinds and the page that follows the finger are items of 1.0; the thermostat and media player ports are not scheduled.

## 0.2.0 - 2026-12-02 - CppReflectUI

The rename is a breaking change, so this is 0.2.0 and not 0.1.1. The items planned for 0.2 (child node kinds such as tabs and menu pages, a page that follows the finger, the thermostat and media player ports) move to 0.3; the roadmap on the status page lists them with their sizes.

### lvgl26 is now CppReflectUI

The project has a new name, a home of its own, new build names, a new namespace and new header paths. A program changes its CMake lines, its includes and the namespace in its code. No old name is kept as an alias.

| Was | Is |
|---|---|
| lvgl26 | CppReflectUI |
| `github.com/filipsajdak/lvgl26` | `github.com/CppReflectUI/CppReflectUI` (GitHub redirects the old address) |
| `filipsajdak.github.io/lvgl26` | `cppreflectui.github.io` |
| CMake options `LVGL26_*` (`LVGL26_TTF`, `LVGL26_PNG`, ...) | `CPPREFLECTUI_*` (`CPPREFLECTUI_TTF`, `CPPREFLECTUI_PNG`, ...) |
| CMake functions `lvgl26_*()` (`lvgl26_settings`, `lvgl26_editor_support`, ...) | `cppreflectui_*()` |
| CMake targets `lvgl26::lvgl26`, `lvgl26::signal_type` | `cppreflectui::cppreflectui`, `cppreflectui::signal_type` |
| `FetchContent_Declare(lvgl26 ...)` | `FetchContent_Declare(cppreflectui ...)` |
| The settings file `lvgl26.json` and its schema `lvgl26-settings.schema.json` | `cppreflectui.json`, `cppreflectui-settings.schema.json` |
| The vendor key in token files, `$extensions` `io.github.filipsajdak.lvgl26` | `io.github.cppreflectui` |
| Signal's files in the build directory, `lvgl26/signal/day.json` | `cppreflectui/signal/day.json` |
| The Claude Code plugin `lvgl26@lvgl26` | `cppreflectui@cppreflectui` |
| The MCP server's default name `lvgl26` | `cppreflectui` |
| The namespace `lv::` (`lv::group`, `lv::state`, ...) | `crui::` (`crui::group`, `crui::state`, ...). LVGL's own `lv_` and `LV_` names are not touched |
| The headers `<lv/lv.hpp>`, `<lv/all.hpp>`, `<lv/list.hpp>`, ... | `<crui/crui.hpp>`, `<crui/all.hpp>`, `<crui/list.hpp>`, ... (the directory `include/lv` is now `include/crui`) |
| The prefix of the library's compile-time messages, `lv: ...` | `crui: ...` |

A token file of a project names the vendor key in its `$extensions`: replace `io.github.filipsajdak.lvgl26` with `io.github.cppreflectui`, or the reader does not see those entries. To move a program's code: replace `lv::` with `crui::` and `<lv/` with `<crui/`, and `<crui/lv.hpp>` with `<crui/crui.hpp>`; `perl -pi -e 's/\blv::/crui::/g; s#<lv/lv\.hpp>#<crui/crui.hpp>#g; s#<lv/#<crui/#g' <files>` does it.

### What else is new

- **The site:** a new overview with a tutorial showcase, a contribute-and-fund band and an FAQ; guides for working with agents (`docs/agents.md`, `docs/agent-kit.md`); a design page built around the pieces of a design system, each shown as a picture, as token JSON and as code; design tools (Penpot tried, Figma and Claude Design as documented); comparisons with Qt, Slint and TouchGFX; a status page with a roadmap by milestone, sizes and a way to fund each item.
- **Discovery:** `robots.txt`, a sitemap, canonical and Open Graph tags, JSON-LD and an `llms.txt` that says what the project is and when to choose it.
- **Contributing and funding:** `CONTRIBUTING.md`, a DCO sign-off check, the "Fund a feature or partnership" issue template, and a roadmap (`docs/roadmap.json`) that the pages are written from.
- **Docs that stay true:** a `Header:` line on every page that teaches an opt-in header, checked against the code the page shows; measured numbers written by one tool with their date; a check that fails a snippet marker with no code block; checks of heading levels, contrast (WCAG AA) and keyboard access on the site.
- **`<crui/all.hpp>`** now includes swipes and holds (`gesture.hpp`) and icons (`icons.hpp`); `icons_font.hpp` is left out because of its compile cost.

## 0.1.0 - 2026-11-29 - public preview (released as lvgl26)

The first tagged version. Names and signatures can still change; tell us what gets in your way (see "Feedback" in the README).

### What you can build

- A screen as one constexpr tree in the call form, `lv::group({...}, child, child)`, with typed values (mp-units quantities, strong types), `lv::state`, `lv::computed` and `lv::bind`.
- Pages with `lv::shown`: transitions in both directions (the order of the state's values), a transition for each page, swipes (`lv::swiped`, `.on_swiped`) and a hold with progress (`lv::hold`).
- Looks from Design Tokens Format 2025.10 files: `lv::look`, `lv::mode_look` (Day/Dark), live theme switching (`display.follow`), token files that refer to another file (`lv::tokens_over`) and resolver documents (`lv::resolved_tokens`).
- Signal, a design system that comes with lvgl26: day and dark themes, typefaces, motion tokens, coherent press transitions.
- Fonts drawn by the compiler (`lv::font_of`, one font per file), icons (Phosphor, `lv::icon`), extra characters (`lv::ascii_plus`, `lv::latin1`), pictures and masks decoded by the compiler (`lv::image_of`, `lv::mask_file`), and animation of style values (`lv::animate` with `lv::in`).
- Tasks (`co_await` of clicks, time and animations), lists, repetition, run-time documents, and an agent kit.

### Examples

- The coffee machine tutorial: seven programs, from one screen to a project split into files with a Service page and a Day/Dark switch, each with pictures a test compares.
- 85 ported LVGL examples, two ports (a Qt Quick treadmill, a Slint printer), and two WebAssembly demos on the site (experimental).

### Small targets

- One `view.set<"value", "range">(...)` links only its setters; contracts stop the device for about 0.4 KB on a Cortex-M4; lvgl26 builds with `-flto`, without LVGL's flex, and without paths of the build machine in the firmware. The slice is within about 7 percent of plain C.

### Known limits

- GCC 16.2 or newer only (reflection). No precompiled headers (GCC bug 128909).
- Not yet: child node kinds such as tabs and menu pages, a page that follows the finger, the thermostat and media player ports. These are planned for 0.2.
