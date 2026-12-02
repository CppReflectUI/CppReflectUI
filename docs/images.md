# Images

The compiler decodes a PNG file and stores its pixels in read-only memory, in the form the display draws fastest. The device needs no decoder and no heap.

Header: `<crui/image.hpp>`; `<crui/encoded_image.hpp>` for files that the device decodes.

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
  crui::label({.align = "bottom_mid", .text = "Two pictures, no decoder on the device"})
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
  crui::label({.align = "bottom_mid", .text = "Two pictures, no decoder on the device"})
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

## Rules and limits

- The file is a PNG with 8 bits for each channel: grey, RGB or a palette, with or without alpha. Interlaced and 16-bit files are refused with a message.
- A grey or RGB file that names one colour as see-through is stored with alpha.
- Where LVGL is built to want rows of a multiple of some bytes, opaque rows are padded to it.
- A picture is at most 65535 pixels each way, with rows of at most 65535 bytes: LVGL's own limits.
- The picture keeps its size: see-through borders are not cut off.
- Photos and whole-screen backgrounds are better kept as JPEG: see `crui::encoded_image` above.
