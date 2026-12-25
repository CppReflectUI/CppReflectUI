# Images

The compiler decodes a PNG file and stores its pixels in read-only memory, in the form the display draws fastest. The device needs no decoder and no heap.

Header: `<crui/image.hpp>`; `<crui/encoded_image.hpp>` for files that the device decodes; `<crui/pixels.hpp>`, `<crui/painted.hpp>` for a picture the program writes, `<crui/collage.hpp>` for several of them in one collage, `<crui/color_rule.hpp>` for a rule that changes the colours where a picture is decoded.

A picture decoded by the compiler is in `#include <crui/image.hpp>`, and one decoded on the device in `#include <crui/encoded_image.hpp>` (see [Which header](which-header.md)).

![A sun with rays on a blue sky gradient, and a line of text below](media/images.png)

## Embed a file and name its picture

<!-- snippet: examples/images/main.cpp files -->
```cpp
constexpr unsigned char sky_png[] = {
#embed "sky.png"
};
constexpr unsigned char sun_png[] = {
#embed "sun.png"
};

constexpr auto sky =
  crui::image_file<sky_png>;  // every pixel opaque: stored as the display's own pixels
constexpr auto sun =
  crui::image_file<sun_png>;  // see-through around the sun: stored with an alpha plane
```

`crui::image_file` is what an image widget takes as its `.src`:

<!-- snippet: examples/images/main.cpp tree -->
```cpp
constexpr auto ui = crui::box(
  {.size = {320 * px, 240 * px}}, crui::image({.align = "center", .src = sky}),
  crui::image({.align = "center", .src = sun}),
  crui::label({
    .align = "bottom_mid",
    .text  = "Two pictures, no decoder on the device",
    .style = crui::contrast_unchecked<"the text is below the pictures">,
  })
);
```

## How a picture is stored

The compiler looks at the picture and at the display's colour depth, and chooses:

| The picture | 16-bit display | 32-bit display |
|---|---|---|
| Every pixel opaque | RGB565: two bytes for each pixel | XRGB8888: four bytes |
| Some pixels see-through | RGB565 and a byte of alpha: three bytes | ARGB8888: four bytes |

- An opaque picture in the display's own format is drawn by copying rows.
- Nothing is compressed. LVGL's compressed forms need the whole picture on the heap to draw it.

## A mask that a style tints

A shape that is drawn in one colour, such as steam or a shadow, needs no colour in its pixels. `crui::mask_file` stores one byte for each pixel, and the style `image_recolor` paints it:

```cpp
constexpr unsigned char steam_png[] = {
#embed "steam.png"
};

constexpr auto steam = crui::mask_file<steam_png>;
```

- A mask is in `#include <crui/image.hpp>` and is the `.src` of a `crui::image`, like `crui::image_file`.
- The byte of a pixel is its alpha when the file has a see-through pixel. Otherwise it is the grey value of the pixel, so a white shape on black works as it is.
- The grey value is `(77 red + 150 green + 29 blue) / 256`, the weights of Rec. 601.
- The form is A8 at 8 bits for each pixel, on a display of any colour depth. A picture of 200 x 200 pixels is 40 KB in flash.
- A mask is always decoded by the compiler. `crui::encoded_image` has none, because LVGL's decoders make coloured pixels.
- The colour comes from a token: `.image_recolor` with `.image_recolor_opa` of 255.

## Other colours from the same file

A light picture often needs a dark form, and a second file for it is twice the art to draw. A colour rule makes the dark form from the same file: a function that says what each colour becomes, asked where the picture is decoded. It is in `#include <crui/color_rule.hpp>`.

![The map of a small town twice: pale with blue water, and dark with the same blue water](media/color_rule.png)

<!-- snippet: examples/color_rule/main.cpp rule -->
```cpp
// An invented town, with a palette of seven colours.
constexpr unsigned char town_png[] = {
#embed "town.png"
};

constexpr auto by_day   = crui::image_file<town_png>;
constexpr auto by_night = crui::image_file<town_png, crui::lightness_inverted>;
```

- `crui::lightness_inverted` turns the lightness round and keeps the hue and the saturation, as HSL defines them: white becomes black, a pale blue a deep one. Applied to its own result it gives the first colour again, exactly.
- A full yellow, red or blue is halfway between black and white in HSL, so it stays as it is, and a bright line stays bright.
- A rule is a `crui::color_rule`, a function that takes one colour and gives one. Your own may be a lambda, whose colour has the channels `red`, `green` and `blue`: `crui::image_file<town_png, [](auto c) { c.blue = 0; return c; }>`.
- The compiler asks the rule, so the device does nothing. The picture with a rule is a second picture in flash, and costs compile time of its own; a file that shows both decodes them once.
- The rule gets the colour of the file, before a display of 16 bits rounds it, and never the transparency, which stays.
- A mask has no colours, and LVGL decodes a `crui::encoded_image` each time it is drawn: neither takes a rule.
- This is not the style `image_recolor`, which mixes one colour into a picture each time it is drawn.

A picture that the program decodes while it runs takes the same rules: see [A decoder and its colours](#a-decoder-and-its-colours).

## What a picture costs

Measured on <!-- number: measured.date -->2026-12-02<!-- /number --> with [docs_measure.py](https://github.com/CppReflectUI/CppReflectUI/blob/main/tools/docs_measure.py), as the work of the compiler on top of the core; the size in flash is the pixels:

| Picture | Compile time, G instructions | In flash, 16-bit display |
|---|---|---|
| 32 x 32, see-through | <!-- number: measured.derived.image_32_alpha_marginal_g|1 -->1.0<!-- /number --> | 3 KB |
| 128 x 128, see-through | <!-- number: measured.derived.image_128_alpha_marginal_g|1 -->14.3<!-- /number --> | 48 KB |
| 128 x 128, opaque | <!-- number: measured.derived.image_128_opaque_marginal_g|1 -->11.5<!-- /number --> | 32 KB |

## The size limit

By default a picture is at most 16384 pixels (128 x 128), because a large one makes the build slow. A whole 320 x 240 screen costs seven to fourteen seconds. A larger file stops the build:

```text
error: crui: this picture is 200 x 100 pixels, and the compiler decodes at most 16384 (a large
picture makes the build slow). To allow it, raise limits.compile_time_image in the settings.
```

The limit is a project setting, in the [settings file](settings.md):

```json
{"limits": {"compile_time_image": {"value": 76800, "unit": "px"}}}
```

## Pictures of a program in several files

`crui::image_file<sky_png>` decodes the picture in the file that writes it. A program of many files that shows the same picture in each decodes it in each, and holds its pixels once for each. Decode each picture once, in a file of its own, and name it everywhere else:

<!-- snippet: examples/images_split/main.cpp tree -->
```cpp
constexpr auto ui = crui::box(
  {.size = {320 * px, 240 * px}}, crui::image({.align = "center", .src = crui::image_of<"sky">}),
  crui::image({.align = "center", .src = crui::image_of<"sun">}),
  crui::label({
    .align = "bottom_mid",
    .text  = "Two pictures, no decoder on the device",
    .style = crui::contrast_unchecked<"the text is below the pictures">,
  })
);
```

`crui::image_of<"sky">` is the picture that one file of the program defines under that name. A file that names a picture holds only its address, which is a constant whatever the picture holds, so it decodes nothing.

The picture is decoded by one file for each picture, `image_sun.cpp` for this one. It embeds the PNG file and defines the object from its picture:

<!-- snippet: examples/images_split/image_sun.cpp image -->
```cpp
#include <crui/image.hpp>

namespace {

constexpr unsigned char sun_png[] = {
#embed "sun.png"
};

}  // namespace

template <>
const crui::decoded_image crui::image_object<"sun"> = *crui::image_file<sun_png>;
```

- The object is the description of the picture (`crui::decoded_image`); its pixels stay in the file that decodes it. A mask is defined the same way, from `*crui::mask_file<steam_png>`.
- Define a picture before you name it in the same file, never after: a file that names a picture and defines it later stops with "specialization after instantiation".
- No token names a picture, so a name is not checked where it is written. A picture that is named and has no defining file stops the build, before the link, with the name of the file to add: `main.cpp:12: the picture 'sky' has no file that defines it. Add image_sky.cpp with ...`. `CPPREFLECTUI_CHECK_IMAGES=OFF` turns the check off. A library that defines pictures for its users lists their names in the property `CPPREFLECTUI_IMAGES` of its target.
- Both forms live together. Switch to the split form when a second file shows a picture that the first decodes.
- The picture of the example is the one of the example above, pixel for pixel.

## A picture kept as its file

A photo, or a picture too large for the compiler, can stay a file. `crui::encoded_image` keeps the bytes of a PNG or JPEG as they are, and LVGL's decoder draws them on the device:

```cpp
constexpr unsigned char photo_jpg[] = {
#embed "photo.jpg"
};

crui::image({.src = crui::encoded_image<photo_jpg>})
```

| | `crui::image_file` | `crui::encoded_image` |
|---|---|---|
| In flash | The pixels | The file, which is much smaller |
| On the device | Nothing | The decoder's code, and heap while the picture is drawn |
| Files | PNG | PNG, baseline JPEG |
| Build | Compile time for each picture | None |

- The decoders are off by default. Turn them on before CppReflectUI is added: `set(CPPREFLECTUI_PNG ON)`, `set(CPPREFLECTUI_JPEG ON)`.
- LVGL decodes a PNG into four bytes for each pixel on its heap, and a JPEG in small blocks.
- Without LVGL's image cache, a picture is decoded again each time it is drawn.
- A progressive JPEG is refused with a message: LVGL's decoder reads baseline files only.

## A picture the program writes

Some pictures do not exist when the program is built: a map tile that arrives over a network, a camera frame, a chart of measured values. `crui::pixels` is a picture whose pixels the program writes while it runs, in memory the program gives it:

![A dark chart with a grid and a yellow saw-tooth line, and a line of text below](media/pixels.png)

<!-- snippet: examples/pixels/main.cpp picture -->
```cpp
constexpr int wide = 240;
constexpr int high = 96;

constinit crui::pixel_room<wide, high> room;  // the bytes, all zeros until they are written
constinit crui::pixels chart{room};           // the picture over them
```

An image follows the picture as it follows a state:

<!-- snippet: examples/pixels/main.cpp tree -->
```cpp
constexpr auto ui = crui::box(
  {.size = {320 * px, 240 * px}}, crui::image({.align = "center", .src = crui::bind(chart)}),
  crui::label({
    .align = "bottom_mid",
    .text  = "Drawn by the program, pixel by pixel",
    .style = crui::contrast_unchecked<"the text is below the picture">,
  })
);
```

The program writes the pixels and then says that they changed:

<!-- snippet: examples/pixels/main.cpp draw -->
```cpp
constexpr auto ground = crui::rgb(0x10202c);
constexpr auto grid   = crui::rgb(0x2c4858);
constexpr auto trace  = crui::rgb(0xffb000);

constexpr int grid_every = 24;  // pixels between two lines of the grid
constexpr int teeth      = 4;   // of the saw the trace follows
constexpr int margin     = 8;   // the trace stays this far from the upper and the lower edge

// How high the trace is at `x`: a saw that rises and falls.
constexpr int trace_at(int x) {
  const int tooth = wide / teeth, swing = high - 2 * margin;
  const int along = x % tooth;
  const int up    = along < tooth / 2 ? along : tooth - along;
  return high - margin - up * swing / (tooth / 2);
}

void draw() {
  chart.fill(ground);
  for (int y = 0; y < high; ++y)
    for (int x = 0; x < wide; ++x)
      if (x % grid_every == 0 || y % grid_every == 0) chart.put(x, y, grid);
  for (int x = 0; x < wide; ++x) chart.put(x, trace_at(x), trace);
  chart.changed();  // the image draws again
}
```

- The room holds the pixels in the display's own form: two bytes a pixel on a display of 16 bits, four otherwise. It is all zeros at the start, so it takes no space in the program's file, and a board may place it in external memory.
- The picture keeps the address of its room, and the widgets keep the address of the picture: both are declared before the tree, never copied, and outlive the widgets that follow them.
- `put(x, y, colour)` and `fill(colour)` take a colour. A decoder that makes the display's bytes itself writes into `row(y)`, or into `rows()`, all rows as one piece with `stride()` bytes from one row to the next.
- Nothing follows a single `put`. Call `changed()` once after a batch of writes, and every image that follows the picture draws again.
- Write the pixels where the tree is changed, in the loop of the application. A task of another thread hands the bytes over first.
- The picture is opaque. It has no alpha plane and no palette.
- CppReflectUI allocates nothing for it.
- It is written for LVGL's image cache turned off, which is LVGL's default. With the cache on, LVGL may keep drawing the pixels it remembered.

### A decoder and its colours

A decoder reads the colours of a file: a palette and a place in it for each pixel, or three or four bytes for each pixel. `crui::pixel_writer` writes such rows into a `crui::pixels`, in the display's form and with each colour as a rule has it ([Other colours from the same file](#other-colours-from-the-same-file)):

<!-- snippet: tests/color_rule.cpp writer -->
```cpp
constexpr int side = 4;
constinit crui::pixel_room<side, side> room;
constinit crui::pixels tile{room};

// What a decoder hands over: the colours of a palette, and for each pixel its place among them.
struct decoded {
  std::span<const std::uint8_t> palette;  // red, green and blue of each colour
  std::span<const std::uint8_t> places;
};

void show(const decoded& file, bool dark) {
  crui::pixel_writer writer{dark ? crui::lightness_inverted : crui::color_kept};
  writer.palette(file.palette);
  for (int y = 0; y < tile.height(); ++y)
    writer.put_indexed(tile.row(y), file.places.subspan(static_cast<std::size_t>(y * side), side));
  tile.changed();
}
```

- The rule is chosen while the program runs. `crui::color_kept` is the one that changes nothing.
- A palette is asked about once for each of its colours, whatever the size of the picture. `put_rgb` and `put_rgba` ask once for each pixel; `put_rgba` does not read the alpha, because a `crui::pixels` is opaque.
- For another rule, decode the picture again: the pixels of a 16-bit display are rounded, so they are no longer the colours of the file.
- The writer holds the palette, 512 bytes on a 16-bit display and 1024 otherwise. Nothing is allocated.

## A sheet the program paints

A picture that moves a great deal, such as a map that turns under a finger, is not worth keeping twice. `crui::painted` paints the widget that holds it, as LVGL draws it, over its background and under its other children. The function it takes is called once for each line of pixels, with the values of the states named after it, and a change of one of them draws the widget again:

![A dark street grid with yellow lanes, turned by a few degrees, with the words Old Town in the middle](media/painted.png)

<!-- snippet: examples/painted/main.cpp paint -->
```cpp
constexpr int wide   = 320;  // the screen
constexpr int high   = 240;
constexpr int across = 3;  // tiles each way from the middle one

// The tiles in rows and columns about the middle of the screen, all turned about it together.
void paint_the_streets(crui::painted_line& line, crui::angle heading, crui::scale zoom) {
  for (int row = -across; row <= across; ++row)
    for (int column = -across; column <= across; ++column)
      crui::copy_turned(
        line,
        tile,
        {.at    = {wide / 2, high / 2},
         .pivot = {column * side, row * side},
         .scale = zoom,
         .turn  = heading}
      );
}
```

<!-- snippet: examples/painted/main.cpp tree -->
```cpp
constinit crui::state<crui::angle> heading{30 * deg};
constinit crui::state<crui::scale> zoom{crui::scale{320}};  // a quarter larger than the tile

// The name stands on a plate of the roads' colour, and the sheet fills the screen to its edges.
constexpr auto plate = crui::style(
  {.bg_color   = crui::raw(lane),
   .bg_opa     = crui::raw(crui::opa::cover),
   .pad_all    = crui::raw(8 * px),
   .radius     = crui::raw(8 * px),
   .text_color = crui::raw(land)}
);
constexpr auto sheet = crui::style(
  {.border_width = crui::raw(0 * px), .pad_all = crui::raw(0 * px), .radius = crui::raw(0 * px)}
);

constexpr auto ui = crui::box(
  {.scroll_dir = "none", .size = {wide * px, high * px}, .style = sheet},
  crui::painted(&paint_the_streets, heading, zoom),
  crui::label({.align = "center", .text = "Old Town", .style = plate})
);
```

- A line has the columns `left()` to `right() - 1` of line `y()` of a widget of `width()` by `height()` pixels. `put(x, colour)` sets one of them and `fill(colour)` all.
- `crui::copy_turned(line, picture, placement)` copies a `crui::pixels`: its pixel `pivot` lies at the widget's place `at`, sized by `scale` (256 is its own size) and turned clockwise by `turn`, in tenths of a degree (an angle in degrees converts). With `repeat` the picture goes on in every direction, as a ground of squares does. Each pixel is the picture's nearest one. Columns the picture does not reach keep what they hold.
- The function changes nothing: LVGL draws a screen in parts, so it may run more than once for a line.
- The pixels are written in the form LVGL draws in, also when that is RGB565 with its two bytes swapped, so a program cannot write the wrong one.
- The painted area is the widget's whole rectangle. A border is painted over, and rounded corners do not cut it.
- Nothing is allocated, and no picture of the widget is kept.

## Pictures in one collage

The tiles of a map, or a plan with markers on it, are several pictures that move, grow and turn as one. `crui::collage` shows them without a paint function: it is a child that paints the widget holding it, as `crui::painted` does, from a `crui::collage_pictures` whose slots the program fills.

<!-- snippet: tests/collage.cpp collage -->
```cpp
constexpr int across = 64, tile = 16;

constinit crui::pixel_room<tile, tile> red_room, green_room;
constinit crui::pixels red{red_room}, green{green_room};
constinit crui::collage_pictures<2> pictures;
constinit crui::state moved{0 * px};
constinit crui::state zoom{crui::scale{256}};
constinit crui::state lowered{0 * px};
constinit crui::state heading{crui::decidegrees{0}};

constexpr auto screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = crui::bind(moved), .y = crui::bind(lowered)},
              pictures)
);
```

<!-- snippet: tests/collage.cpp put -->
```cpp
// Red above and left of the collage's point (0, 0), green below and right of it.
void put_the_two() {
  red.fill(crui::rgb(0xff0000));
  pictures.put(0, red, {-tile, -tile});
  pictures.put(1, green, {0, 0});
}
```

- The collage's point (0, 0) lies at the middle of the widget, moved by `.x` and `.y`; `.scale` (256 is its own size) and `.turn`, in tenths of a degree, size and turn the collage about it. Each takes a state or a computed of exactly that type, and each may be left out.
- `put(slot, picture, at)` lays a `crui::pixels` with its top left corner at `at` of the collage. `put_repeated` lays one that goes on in every direction, such as a ground of squares. `hide(slot)` empties a slot. Slot 0 is drawn first.
- A `put` or a `hide` draws the widget again. After the pixels of a shown picture change, call `changed()`.
- A slot keeps the address of its picture and the collage that of its pictures: declare both at namespace scope.
- Columns that no picture reaches keep what the widget drew under the collage.
- On a chip that reads large pictures through a data cache, state it in the settings (`hardware.data_cache`, see [Project settings](settings.md)): a turned collage is then copied in strips that fit it. The pixels are the same.
- A picture is at most 32767 pixels a side. Nothing is allocated, and no picture of the widget is kept.

### A line over the pictures

A route on a map, or a track on a plan, is a `crui::collage_line`: a line through many points that lies over the pictures and moves, grows and turns with them.

<!-- snippet: tests/collage.cpp line -->
```cpp
constexpr std::size_t most_points = 200;
constinit crui::collage_pictures<1> none;
constinit crui::collage_line<most_points> way;
constexpr auto lined_screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = crui::bind(moved)}, none, way)
);
```

- `put(points)` copies the points, each a `crui::point` of the collage, and shows the line. It takes any range of them, and says false when the line has no room for all.
- `draw_as({.color, .width, .edge_color, .edge_width})` says how it looks. The width is of the screen: it stays when the collage is sized. The edge, on both sides, keeps the line apart from a picture of a near colour.
- `place(at, scale)` lays the line's point (0, 0) at `at` of the collage, the line sized by `scale` about it. A map that moves on or changes its zoom calls it, and puts the points once.
- `hide()` takes the line away, and a later `put` shows it again.
- The collage keeps the address of the line: declare it at namespace scope.
- Only the points near what is drawn cost time, so a line may have thousands of them. Until its first `put` a line is all zeros, so a device can keep a large one in external memory with nothing in flash.

### The pictures as its children

When the program knows its pictures where it writes the tree, they are the collage's children instead of slots it fills. Each is written as a `crui::image`, and the first is drawn first. LVGL gets no image widget for them: the collage copies their pixels itself.

<!-- snippet: tests/collage.cpp children -->
```cpp
constexpr auto declared_screen = crui::group(
  {.scroll_dir = "none", .size = {across * px, across * px}, .style = bare},
  crui::collage({.scale = crui::bind(zoom), .turn = crui::bind(heading), .x = crui::bind(moved), .y = crui::bind(lowered)},
              crui::image({.inner_align = "tile", .src = crui::bind(ground)}),
              crui::image({.src = crui::bind(corner), .x = -tile * px, .y = -tile * px}),
              crui::image({.hidden = crui::bind(lost), .src = crui::bind(marker), .x = crui::bind(marker_x),
                           .y = crui::bind(marker_y)}))
);
```

- A picture takes `.src`, `.x`, `.y`, `.hidden` and `.inner_align = "tile"`, in the alphabetical order of all properties. Anything else is a compile error that names it: to size or turn the pictures use `.scale` and `.turn` of the collage.
- `.src` is `crui::bind` of a `crui::pixels`. The collage draws the widget again after `changed()` of that picture, with no call to the collage.
- `.x` and `.y` are the picture's top left corner from the collage's point (0, 0), in pixels: a constant, or a state or a computed of a `crui::length`. A percentage or `crui::size_content` is refused as a constant and must not be what such a state holds.
- `.hidden` is `true`, `false` or follows a state.
- `.inner_align = "tile"` makes the picture go on in every direction, as `put_repeated` does.
- The collage is the one child of its kind in a widget, and other widgets lie over what it paints: put them beside it, `crui::group({...}, crui::collage(...), crui::label({...}))`.
- Use `crui::collage_pictures` when the pictures are chosen while the program runs.

`examples/watch` shows its map so.

## Rules and limits

- The file is a PNG with 8 bits for each channel: grey, RGB or a palette, with or without alpha. Interlaced and 16-bit files are refused with a message.
- A grey or RGB file that names one colour as see-through is stored with alpha.
- Where LVGL is built to want rows of a multiple of some bytes, opaque rows are padded to it.
- A picture is at most 65535 pixels each way, with rows of at most 65535 bytes: LVGL's own limits.
- The picture keeps its size: see-through borders are not cut off.
- Photos and whole-screen backgrounds are better kept as JPEG: see `crui::encoded_image` above.
