# Build a coffee machine in seven steps

This tutorial builds the touch panel of a coffee machine, 480 x 320, in seven programs. Each step adds one idea, and the page shows only what changed. The design is the mock-up in [`design/coffee`](https://github.com/CppReflectUI/CppReflectUI/tree/main/design/coffee): every step has its layout from the first one, and grows richer.

![The finished machine: the title CHOOSE A DRINK, the step dots 1 / 4 and a gear; four tiles with a photo, a name and a price, the espresso tile filled black with lime text and a tick; the button NEXT](media/coffee-7.png)

Each step is a whole program in [`examples/coffee/`](https://github.com/CppReflectUI/CppReflectUI/tree/main/examples/coffee). A test builds it, runs it without a window, drives it with a finger where the step takes one, and compares the pictures it draws with the ones on this page, byte for byte.

| Step | Folder | What it adds |
|---|---|---|
| 1 | `1-screen` | A screen of photo tiles as one tree, a state, and looks and fonts from your own token file |
| 2 | `2-values` | Values that say what they are, set with steppers |
| 3 | `3-pages` | A page per screen, which slides in, and swipes |
| 4 | `4-time` | A ring that fills while the machine brews, a hold that cancels, and a cup that lands |
| 5 | `5-design` | Signal's colours by reference, a look that follows the mode, and icons |
| 6 | `6-files` | The same program, split into files by screen |
| 7 | `7-service` | A service page from the top, the display's mode, and the program's settings |

## 1. A screen

The reader chooses a drink from four tiles. From this first step the screen has the layout of the mock-up in [`design/coffee`](https://github.com/CppReflectUI/CppReflectUI/tree/main/design/coffee). The title is top left and the step top right; below come the content, and a footer with the button that goes on.

The drink is a state of an enum. For each drink, `crui::computed` makes a value from the state, whether it is the chosen one, and stores nothing.

<!-- snippet: examples/coffee/1-screen/main.cpp state -->
```cpp
// What the reader chooses.
enum class drink { espresso, lungo, cappuccino, latte };

constinit crui::state chosen{drink::espresso};

// For each drink, whether it is the chosen one: a value made from the state.
template <drink D>
constinit crui::computed picked{[](drink d) { return d == D; }, chosen};
```

The photos are PNG files, cut out, that the compiler decodes into the pixels the display draws. Tables in the order of the enum hold what a tile shows of each drink.

<!-- snippet: examples/coffee/1-screen/main.cpp photos -->
```cpp
// A photo of each drink, cut out, at 1.5 x target: the compiler decodes it.
constexpr unsigned char espresso_png[] = {
#embed "../assets/espresso-72.png"
};
constexpr unsigned char lungo_png[] = {
#embed "../assets/lungo-72.png"
};
constexpr unsigned char cappuccino_png[] = {
#embed "../assets/cappuccino-72.png"
};
constexpr unsigned char latte_png[] = {
#embed "../assets/latte-72.png"
};

// What a tile shows of each drink, in the order of the enum.
constexpr decltype(crui::image_file<espresso_png>) photos[] = {
  crui::image_file<espresso_png>,
  crui::image_file<lungo_png>,
  crui::image_file<cappuccino_png>,
  crui::image_file<latte_png>,
};
constexpr const char* names[]  = {"ESPRESSO", "LUNGO", "CAPPUCCINO", "LATTE"};
constexpr const char* prices[] = {"2.20", "2.40", "3.10", "3.40"};
```

A tile is a part: a function that returns a piece of tree, one for each drink. It is checked while its drink is the chosen one, and a click chooses it. The screen is the header, the tiles and the footer.

<!-- snippet: examples/coffee/1-screen/main.cpp drinks -->
```cpp
// A tile: the photo, the name and the price. It is checked while its drink is the chosen one.
template <drink D>
constexpr auto tile() {
  return crui::button(
    {
      .checked    = crui::bind(picked<D>),
      .style      = crui::look<"tile">,
      .on_clicked = [] { chosen = D; },
    },
    crui::image({.src = photos[std::to_underlying(D)]}),
    crui::group(
      {.clickable = false,
       .size      = {crui::size_content, crui::size_content},
       .style     = crui::look<"tile-text">},
      crui::label({.text = names[std::to_underlying(D)], .style = label_text}),
      crui::group(
        {.clickable = false,
         .size      = {crui::size_content, crui::size_content},
         .style     = crui::look<"price-row">},
        crui::label({.text = prices[std::to_underlying(D)], .style = price_text}),
        crui::label({.text = "€", .style = crui::look<"currency"> | currency_text})
      )
    )
  );
}

constexpr auto tiles = crui::group(
  {.id = "tiles", .style = crui::look<"tiles">},
  crui::group({.style = crui::look<"tile-row">}, tile<drink::espresso>(), tile<drink::lungo>()),
  crui::group({.style = crui::look<"tile-row">}, tile<drink::cappuccino>(), tile<drink::latte>())
);

constexpr auto ui = crui::group(
  {.style = crui::look<"page">}, header("CHOOSE A DRINK", 1, "1 / 4"), tiles,
  footer(no_back, primary("NEXT"))
);
```

The header and the footer are parts too, and every screen of the machine uses them.

<!-- snippet: examples/coffee/1-screen/main.cpp parts -->
```cpp
// The header: the title top left, and the step top right as dots and "n / 4".
constexpr auto dot(bool on) {
  return crui::group({.style = on ? crui::look<"dot dot-on"> : crui::look<"dot">});
}

constexpr auto header(const char* title, int step, const char* count) {
  return crui::group(
    {.id = "header", .style = crui::look<"header">},
    crui::label({.id = "title", .text = title, .style = crui::look<"title"> | title_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"dots">},
      dot(step >= 1),
      dot(step >= 2),
      dot(step >= 3),
      dot(step >= 4),
      crui::label({.text = count, .style = crui::look<"step"> | caption_text})
    )
  );
}

// The footer: going back bottom left, going on bottom right.
constexpr auto primary(const char* text) {
  return crui::button(
    {.style = crui::look<"primary">}, crui::label({.text = text, .style = label_text})
  );
}

// A screen with nothing to go back to keeps the place empty.
constexpr auto no_back = crui::group({.size = {crui::size_content, crui::size_content}});

constexpr auto footer(crui::tree_node auto back, crui::tree_node auto next) {
  return crui::group({.id = "footer", .style = crui::look<"footer">}, back, next);
}
```

A node names its look, and the token file says how it looks. The project names its token file once, as `crui::design<crui::override>`. The values come first: colours, spaces, sizes, and the layout as named tokens, so that the footer's height is a token whose description says `target + space-4`. Then each group is a look, its entries named for the style properties they set. A look's layer (`pressed`, `checked`) is a state of the widget.

<!-- snippet: examples/coffee/1-screen/tokens.json -->
```json
{
  "$schema": "https://www.designtokens.org/schemas/2025.10/format.json",
  "$description": "The design of step 1 of the coffee machine tutorial (docs/tutorial.md), after the mock-up in design/coffee: values first, then one group for each look. A look's entries are named for the style properties they set.",
  "color": {
    "$type": "color",
    "ground": {"$value": {"hex": "#ffffff", "colorSpace": "srgb", "components": [1, 1, 1]}},
    "surface": {"$value": {"hex": "#ecedf0", "colorSpace": "srgb", "components": [0.9255, 0.9294, 0.9412]}},
    "surface-raised": {"$value": {"hex": "#dcdee3", "colorSpace": "srgb", "components": [0.8627, 0.8706, 0.8902]}},
    "line": {"$value": {"hex": "#c4c7cf", "colorSpace": "srgb", "components": [0.7686, 0.7804, 0.8118]}},
    "line-strong": {"$value": {"hex": "#5f626c", "colorSpace": "srgb", "components": [0.3725, 0.3843, 0.4235]}},
    "reading": {"$value": {"hex": "#0a0a0c", "colorSpace": "srgb", "components": [0.0392, 0.0392, 0.0471]}},
    "muted": {"$value": {"hex": "#4a4d57", "colorSpace": "srgb", "components": [0.2902, 0.302, 0.3412]}},
    "active": {"$value": {"hex": "#0a0a0c", "colorSpace": "srgb", "components": [0.0392, 0.0392, 0.0471]}},
    "on-active": {"$value": {"hex": "#d4ff3a", "colorSpace": "srgb", "components": [0.8314, 1, 0.2275]}}
  },
  "space": {
    "$type": "dimension",
    "none": {"$value": {"value": 0, "unit": "px"}},
    "1": {"$value": {"value": 4, "unit": "px"}},
    "2": {"$value": {"value": 8, "unit": "px"}},
    "3": {"$value": {"value": 12, "unit": "px"}},
    "4": {"$value": {"value": 16, "unit": "px"}},
    "6": {"$value": {"value": 24, "unit": "px"}}
  },
  "size": {
    "$type": "dimension",
    "screen-width": {"$value": {"value": 480, "unit": "px"}, "$description": "The machine's screen, landscape."},
    "screen-height": {"$value": {"value": 320, "unit": "px"}},
    "target": {"$value": {"value": 48, "unit": "px"}, "$description": "The smallest touch target: every control is at least this in both directions."},
    "photo": {"$value": {"value": 72, "unit": "px"}, "$description": "The photo of a drink on its tile: 1.5 x target."},
    "button": {"$value": {"value": 144, "unit": "px"}, "$description": "The narrowest button with a word: 3 x target."}
  },
  "layout": {
    "$type": "dimension",
    "margin": {"$value": "{space.6}", "$description": "Left and right of every screen."},
    "gap": {"$value": "{space.3}", "$description": "Between blocks, and between the content and the footer."},
    "pad": {"$value": "{space.4}", "$description": "Inside a tile."},
    "dot": {"$value": "{space.3}", "$description": "A dot of the step: a square."},
    "header-height": {"$value": "{size.target}", "$description": "The header: target."},
    "footer-height": {"$value": {"value": 64, "unit": "px"}, "$description": "The footer: target + space-4."}
  },
  "font": {
    "$type": "fontFamily",
    "display": {"$value": "Barlow Condensed"},
    "text": {"$value": "Barlow"}
  },
  "opacity": {
    "$type": "number",
    "quiet": {"$value": 0.8, "$description": "Text beside a value that names its unit, such as the currency."}
  },
  "text": {
    "$type": "typography",
    "title": {"$value": {"fontFamily": "{font.text}", "fontSize": {"value": 24, "unit": "px"}, "fontWeight": 600, "letterSpacing": {"value": 2, "unit": "px"}, "lineHeight": 1.1667}, "$extensions": {"io.github.cppreflectui": {"extra_characters": "\u20ac"}}},
    "label": {"$value": {"fontFamily": "{font.text}", "fontSize": {"value": 16, "unit": "px"}, "fontWeight": 700, "letterSpacing": {"value": 1, "unit": "px"}, "lineHeight": 1.25}},
    "price": {"$value": {"fontFamily": "{font.display}", "fontSize": {"value": 24, "unit": "px"}, "fontWeight": 700, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1.1667}},
    "currency": {"$value": {"fontFamily": "{font.text}", "fontSize": {"value": 13, "unit": "px"}, "fontWeight": 600, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1.3846}, "$extensions": {"io.github.cppreflectui": {"extra_characters": "\u20ac"}}},
    "caption": {"$value": {"fontFamily": "{font.text}", "fontSize": {"value": 13, "unit": "px"}, "fontWeight": 500, "letterSpacing": {"value": 0, "unit": "px"}, "lineHeight": 1.3846}}
  },
  "page": {
    "bg_color": {"$value": "{color.ground}"},
    "bg_opa": {"$type": "number", "$value": 1},
    "pad_left": {"$value": "{layout.margin}"},
    "pad_right": {"$value": "{layout.margin}"},
    "text_color": {"$value": "{color.reading}"},
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "column"
      }
    }
  },
  "header": {
    "height": {"$value": "{layout.header-height}"},
    "pad_column": {"$value": "{layout.gap}"},
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "row",
        "flex_cross_place": "center",
        "flex_track_place": "center"
      }
    }
  },
  "title": {
    "flex_grow": {"$type": "number", "$value": 1}
  },
  "dots": {
    "pad_column": {"$value": "{space.2}"},
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "row",
        "flex_cross_place": "center",
        "flex_track_place": "center"
      }
    }
  },
  "dot": {
    "width": {"$value": "{layout.dot}"},
    "height": {"$value": "{layout.dot}"},
    "bg_color": {"$value": "{color.line}"},
    "bg_opa": {"$type": "number", "$value": 1}
  },
  "dot-on": {
    "bg_color": {"$value": "{color.active}"}
  },
  "step": {
    "pad_left": {"$value": "{space.1}"},
    "text_color": {"$value": "{color.muted}"}
  },
  "tiles": {
    "flex_grow": {"$type": "number", "$value": 1},
    "pad_row": {"$value": "{layout.gap}"},
    "pad_bottom": {"$value": "{layout.gap}"},
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "column"
      }
    }
  },
  "tile-row": {
    "flex_grow": {"$type": "number", "$value": 1},
    "pad_column": {"$value": "{layout.gap}"},
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "row"
      }
    }
  },
  "tile": {
    "flex_grow": {"$type": "number", "$value": 1},
    "min_width": {"$value": "{size.target}"},
    "min_height": {"$value": "{size.target}"},
    "bg_color": {"$value": "{color.surface}"},
    "bg_opa": {"$type": "number", "$value": 1},
    "radius": {"$value": "{space.none}"},
    "shadow_width": {"$value": "{space.none}"},
    "pad_left": {"$value": "{layout.pad}"},
    "pad_right": {"$value": "{layout.pad}"},
    "pad_top": {"$value": "{space.none}"},
    "pad_bottom": {"$value": "{space.none}"},
    "pad_column": {"$value": "{layout.pad}"},
    "text_color": {"$value": "{color.reading}"},
    "pressed": {
      "bg_color": {"$value": "{color.surface-raised}"},
      "color_filter_opa": {"$type": "number", "$value": 0}
    },
    "checked": {
      "bg_color": {"$value": "{color.active}"},
      "text_color": {"$value": "{color.on-active}"},
      "pressed": {"text_color": {"$value": "{color.reading}"}}
    },
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "row",
        "flex_cross_place": "center",
        "flex_track_place": "center",
        "height": "100%"
      }
    }
  },
  "tile-text": {
    "pad_row": {"$value": "{space.1}"},
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "column"
      }
    }
  },
  "price-row": {
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "row",
        "flex_cross_place": "end"
      }
    }
  },
  "currency": {
    "pad_left": {"$value": "{space.1}"},
    "text_opa": {"$value": "{opacity.quiet}"}
  },
  "footer": {
    "height": {"$value": "{layout.footer-height}"},
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_flow": "row",
        "flex_main_place": "space_between",
        "flex_cross_place": "start"
      }
    }
  },
  "primary": {
    "height": {"$value": "{size.target}"},
    "min_width": {"$value": "{size.button}"},
    "pad_left": {"$value": "{space.6}"},
    "pad_right": {"$value": "{space.6}"},
    "bg_color": {"$value": "{color.active}"},
    "bg_opa": {"$type": "number", "$value": 1},
    "radius": {"$value": "{space.none}"},
    "shadow_width": {"$value": "{space.none}"},
    "text_color": {"$value": "{color.on-active}"},
    "pressed": {
      "bg_color": {"$value": "{color.surface-raised}"},
      "text_color": {"$value": "{color.reading}"},
      "color_filter_opa": {"$type": "number", "$value": 0}
    },
    "$extensions": {
      "io.github.cppreflectui": {
        "layout": "flex",
        "flex_main_place": "center",
        "flex_cross_place": "center",
        "flex_track_place": "center"
      }
    }
  }
}
```

The text is set in the machine's own typeface, from the typography tokens: words in Barlow, figures in Barlow Condensed, as in the mock-up. A font is a style to merge with a look; `main.cpp` names each one with `crui::font_of`:

<!-- snippet: examples/coffee/1-screen/main.cpp fonts -->
```cpp
// The fonts of the typography tokens, as styles to merge. The compiler draws each font from the
// machine's typeface in a file of its own (font_text_*.cpp), and this file names it.
constexpr auto title_text =
  crui::style({.text_font = crui::font_of<"text.title">}) | tok.text.title;
constexpr auto label_text =
  crui::style({.text_font = crui::font_of<"text.label">}) | tok.text.label;
constexpr auto price_text    = crui::style({.text_font = crui::font_of<"text.price">});
constexpr auto caption_text  = crui::style({.text_font = crui::font_of<"text.caption">});
constexpr auto currency_text = crui::style({.text_font = crui::font_of<"text.currency">});
```

Fonts live in files of their own. The compiler draws each font from its TrueType file, once, in `font_text_<name>.cpp`: drawn in place, every font would hold its memory in the compiler until the end of `main.cpp`. The build stops before the link when a file names a font that no file draws. Which characters the font holds is said on its token in `tokens.json`, `"extra_characters": "\u20ac"`, the euro sign: the file that draws the font reads it there, and the files that name the font are checked against it ([Text that its font can draw](glyphs.md)).

<!-- snippet: examples/coffee/1-screen/font_text_title.cpp font -->
```cpp
#include "design.hpp"

#include <crui/font.hpp>
#include <crui/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-SemiBold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 600, face_ttf}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.title"> = crui::draw<"text.title">(type);
```

The program checks the screen it drew against the token file. The header is `target` high, the footer `target + space-4`, and the content between them the rest of the screen. A size that does not follow the design ends the program with a code of its own.

<!-- snippet: examples/coffee/1-screen/main.cpp geometry -->
```cpp
// The screen keeps the sizes of the design: each is a token, or a formula of tokens. The header
// is target high with the title in its middle, the footer target + space-4, and the content
// between them the rest. A size that does not follow the design is an exit code of its own.
int geometry(crui::obj screen, crui::mounted<ui>& root) {
  const auto width = tok.size.screen_width->raw(), height = tok.size.screen_height->raw();
  const auto header = tok.size.target->raw(), footer = header + tok.space._4->raw();
  const auto title = root->get<"title">();
  if (screen.get<"width">() != width || screen.get<"height">() != height) return 8;
  if (root->get<"header">().get<"height">() != header) return 4;
  if (std::abs(2 * title.get<"y">() + title.get<"height">() - header) > 1) return 4;
  if (root->get<"footer">().get<"height">() != footer) return 5;
  if (root->get<"tiles">().get<"height">() != height - header - footer) return 6;
  return 0;
}
```

![Step 1: the title CHOOSE A DRINK and the step dots 1 / 4, four tiles with a photo, a name and a price, the espresso tile filled black with lime text, and the button NEXT](media/coffee-1.png)

See [The tree and its widgets](tree.md), [State and bindings](state.md), [Images](images.md), [Looks](looks.md) and [Fonts](fonts.md).

## 2. Values that say what they are

The second screen sets the cup: its strength and its size. A plain `int` would say neither. So the strength is a struct of one member, and the size is an mp-units quantity in millilitres, within what the drink can be made in. The beans, in grams, are made from the strength.

<!-- snippet: examples/coffee/2-values/main.cpp values -->
```cpp
// The strength of a cup, from 1 to 5: a struct of one member says what the number is.
struct strength {
  int value;
};

constexpr strength mildest{1};
constexpr strength strongest{5};

// The size, a quantity in millilitres, within what the drink can be made in.
constexpr auto ml = mp_units::si::milli<mp_units::si::litre>;
using millilitres = decltype(40 * ml);

struct cup_sizes {
  millilitres least, usual, most;
};
constexpr cup_sizes sizes[] = {
  {20 * ml, 40 * ml, 60 * ml},
  {80 * ml, 110 * ml, 150 * ml},
  {140 * ml, 180 * ml, 240 * ml},
  {180 * ml, 240 * ml, 300 * ml},
};
constexpr auto size_step = 10 * ml;

constexpr cup_sizes sizes_of(drink d) { return sizes[std::to_underlying(d)]; }

constinit crui::state bold{strength{3}};
constinit crui::state cup{sizes_of(drink::espresso).usual};

// The beans, a quantity in grams, made from the strength.
constexpr auto least_dose = 6 * g;  // the beans of the mildest cup
constexpr auto dose_step  = 2 * g;  // what one step of strength adds

constinit crui::computed beans{[](strength s) { return least_dose + s.value * dose_step; }, bold};

// The steppers: what each button does, and when it can go no further.
void milder() { bold = strength{std::max(mildest.value, bold.get().value - 1)}; }
void stronger() { bold = strength{std::min(strongest.value, bold.get().value + 1)}; }
void smaller() { cup = std::max(sizes_of(chosen.get()).least, cup.get() - size_step); }
void larger() { cup = std::min(sizes_of(chosen.get()).most, cup.get() + size_step); }

constinit crui::computed at_mildest{[](strength s) { return s.value <= mildest.value; }, bold};
constinit crui::computed at_strongest{[](strength s) { return s.value >= strongest.value; }, bold};
constinit crui::computed at_smallest{
  [](drink d, millilitres c) { return c <= sizes_of(d).least; }, chosen, cup
};
constinit crui::computed at_largest{
  [](drink d, millilitres c) { return c >= sizes_of(d).most; }, chosen, cup
};
```

A state of a plain integer does not compile:

<!-- message: state_plain_int -->
```text
error: static assertion failed: crui: a state of a plain integer does not say what the number is. If it is a measure, give it a unit with mp-units: `crui::state speed{0 * km / h};`. If it counts things, use crui::counter: `crui::state clicks{crui::counter{}};`. For anything else, name it: `struct tab_index { int value; };`. To allow plain integers, set rules.raw_integer_state in the settings.
```

The summary shows the chosen drink. Its photo, name and price are values made from the state, read from tables in the order of the enum. A photo is a pointer, which a state may hold, so the summary's image follows the drink.

<!-- snippet: examples/coffee/2-values/main.cpp photos -->
```cpp
// A photo of each drink, cut out, at 1.5 x target: the compiler decodes it.
constexpr unsigned char espresso_png[] = {
#embed "../assets/espresso-72.png"
};
constexpr unsigned char lungo_png[] = {
#embed "../assets/lungo-72.png"
};
constexpr unsigned char cappuccino_png[] = {
#embed "../assets/cappuccino-72.png"
};
constexpr unsigned char latte_png[] = {
#embed "../assets/latte-72.png"
};

// What a tile shows of each drink, in the order of the enum.
constexpr decltype(crui::image_file<espresso_png>) photos[] = {
  crui::image_file<espresso_png>,
  crui::image_file<lungo_png>,
  crui::image_file<cappuccino_png>,
  crui::image_file<latte_png>,
};
constexpr const char* names[]  = {"ESPRESSO", "LUNGO", "CAPPUCCINO", "LATTE"};
constexpr const char* prices[] = {"2.20", "2.40", "3.10", "3.40"};

// The chosen drink's photo, name and price, for the summary.
constinit crui::computed photo{[](drink d) { return photos[std::to_underlying(d)]; }, chosen};
constinit crui::computed name{[](drink d) { return names[std::to_underlying(d)]; }, chosen};
constinit crui::computed price{[](drink d) { return prices[std::to_underlying(d)]; }, chosen};

// What the fields say of the values.
constexpr std::array strength_words{
  "1 of 5 · Mild", "2 of 5 · Light", "3 of 5 · Medium", "4 of 5 · Strong", "5 of 5 · Intense"
};
constexpr const char* size_ranges[] = {
  "20 to 60 mL", "80 to 150 mL", "140 to 240 mL", "180 to 300 mL"
};

constinit crui::computed strength_word{
  [](strength s) { return strength_words[static_cast<std::size_t>(s.value - mildest.value)]; }, bold
};
constinit crui::computed size_range{
  [](drink d) { return size_ranges[std::to_underlying(d)]; }, chosen
};
```

A stepper is a part: -, what is set, and +. Each button is disabled while its value can go no further. A field puts its name and what it says over the stepper; the strength shows as five segments, each checked up to the strength.

<!-- snippet: examples/coffee/2-values/main.cpp cup -->
```cpp
// A stepper: -, what is set, +. A button that can go no further is disabled.
constexpr auto stepper(
  const crui::dependency auto& at_least, const crui::dependency auto& at_most,
  crui::tree_handler auto less, crui::tree_handler auto more, crui::tree_node auto shown
) {
  return crui::group(
    {.style = crui::look<"stepper">},
    crui::button(
      {.disabled = crui::bind(at_least), .style = crui::look<"square">, .on_clicked = less},
      crui::label({.text = "-", .style = sign_text})
    ),
    shown,
    crui::button(
      {.disabled = crui::bind(at_most), .style = crui::look<"square">, .on_clicked = more},
      crui::label({.text = "+", .style = sign_text})
    )
  );
}

// A field: its name and what it says of its value, over its control.
constexpr auto field(
  const char* text, const crui::dependency auto& note, crui::tree_node auto control
) {
  return crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"field">},
    crui::group(
      {.size = {100 * pct, crui::size_content}, .style = crui::look<"field-top">},
      crui::label({.text = text, .style = crui::look<"overline"> | overline_text}),
      crui::label({.text = crui::bind(note), .style = note_text})
    ),
    control
  );
}

// The strength as five segments: a segment is checked up to the strength.
template <int I>
constinit crui::computed segment_on{[](strength s) { return s.value >= I; }, bold};

template <int I>
constexpr auto segment() {
  return crui::group({.checked = crui::bind(segment_on<I>), .style = crui::look<"segment">});
}

constexpr auto segments = crui::group(
  {.style = crui::look<"segments">}, segment<1>(), segment<2>(), segment<3>(), segment<4>(),
  segment<5>()
);

constexpr auto size_value = crui::group(
  {.style = crui::look<"value">},
  crui::label({.text = crui::bind(cup, "{}"), .style = numeral_text}),
  crui::label({.text = "mL", .style = crui::look<"unit"> | body_text})
);

constexpr auto fields = crui::group(
  {.style = crui::look<"fields">},
  field("STRENGTH", strength_word, stepper(at_mildest, at_strongest, &milder, &stronger, segments)),
  field("SIZE", size_range, stepper(at_smallest, at_largest, &smaller, &larger, size_value))
);

// The summary of the cup: the chosen drink's photo, name, beans and price.
constexpr auto summary = crui::group(
  {.id = "summary", .style = crui::look<"summary">},
  crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"photo-box">},
    crui::image({.id = "summary-photo", .src = crui::bind(photo)})
  ),
  crui::label({.text = crui::bind(name), .style = crui::look<"summary-name"> | label_text}),
  crui::label(
    {.text = crui::bind(beans, "{} g of beans"), .style = crui::look<"beans"> | caption_text}
  ),
  crui::group({.style = crui::look<"spacer">}),
  crui::group(
    {.clickable = false,
     .size      = {crui::size_content, crui::size_content},
     .style     = crui::look<"price-row">},
    crui::label({.text = crui::bind(price), .style = numeral_text}),
    crui::label({.text = "€", .style = crui::look<"unit"> | body_text})
  )
);

constexpr auto your_cup = crui::group(
  {.style = crui::look<"page">}, header("YOUR CUP", 2, "2 / 4"),
  crui::group({.style = crui::look<"cup">}, fields, summary), footer(back("BACK"), primary("BREW"))
);
```

A quantity bound with a format shows its number, and the label beside it says "mL". The program checks this screen against the token file too, and then a stronger cup: 14 g of beans, at 40 mL.

![Step 2: the title YOUR CUP and the step dots 2 / 4; the strength 4 of 5, Strong, with four of five segments filled; the size 40 mL between - and +; the summary of the espresso with 14 g of beans and its price; BACK and BREW](media/coffee-2.png)

See [Values and units](values.md) and [State and bindings](state.md).

## 3. Pages

The two screens become pages of one state, `current`. NEXT and BACK set it, and a button names the screen it goes to.

<!-- snippet: examples/coffee/3-pages/main.cpp screens -->
```cpp
// Where the machine is: one page for each screen, and a button that goes to one.
enum class screen { drinks, your_cup };

constinit crui::state<screen> current{screen::drinks};

template <screen To>
void go() {
  current = To;
}
```

`crui::shown` builds the page of the current screen. Going on, the new page slides in from the right while the old one slides out to the left, in the time and the curve of the token file. Going back, to a screen earlier in the enum, `.enter_back` and `.leave_back` slide the other way. Only when the slide ends is the old page deleted.

<!-- snippet: examples/coffee/3-pages/main.cpp pages -->
```cpp
// The page of the current screen. Going on, the new page slides in from the right and the old one
// out to the left; going back, to an earlier screen of the enum, the other way. The time and the
// curve are the token file's.
constexpr auto width = tok.size.screen_width->raw();
constexpr auto slide_in =
  crui::transition({.x = {width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -width * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, width * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<screen::drinks>(drinks), crui::is<screen::your_cup>(your_cup)
  )
);
```

A swipe does what the footer's buttons do: left goes on, right goes back. The page takes a swipe with `.on_swiped`, and `.scroll_dir = "none"` makes sure a sideways drag is a swipe and not a scroll.

<!-- snippet: examples/coffee/3-pages/main.cpp swipe -->
```cpp
// A swipe right does what BACK does.
void cup_swiped(crui::swipe way) {
  if (way == crui::swipe::right) go<screen::drinks>();
}
```

The test swipes with a finger, sample by sample, from points the tokens give, and checks that a swipe that starts on a tile does not choose it.

![Step 3: half way through the slide, the drinks page leaving to the left and the cup page coming in from the right](media/coffee-3.png)

See [Where a tree lives](mounting.md) and [Swipes, holds and drags](gestures.md).

## 4. Time

BREW starts the brewing. A task fills the ring one second at a time over the drink's brew time and counts the seconds down; when it is done, the machine shows the finished cup. A hold of the ring for a second cancels: `crui::hold` gives `true` when the finger stayed for the whole time.

<!-- snippet: examples/coffee/4-time/main.cpp countdown -->
```cpp
// Each second moves the ring on for a second and counts one down; at the end the cup is ready.
crui::task<> count_down(crui::view<"arc"> ring) {
  const seconds total = brew_time(chosen.get());
  for (left = total; left.get() > 0 * s; left -= 1 * s) {
    const seconds gone = total - left.get();
    co_await crui::animate(
      ring, {.value = {filled(gone, total), filled(gone + 1 * s, total)}}, 1 * sec
    );
  }
  go<screen::enjoy>();
}

// A finger that stays on the ring for a second cancels; one that leaves sooner does not.
crui::task<> hold_to_cancel(crui::view<"obj"> ring) {
  while (!co_await crui::hold(ring, 1 * sec)) {
  }
  go<screen::your_cup>();
}
```

Both tasks belong to the page's widgets, so leaving the page ends them. The brewing page takes no swipe: `.gesture_bubble = false` on it keeps the swipes of what lies in it.

![Step 4: the brewing page of a cappuccino with 20 of its 45 seconds left: the ring more than half full around "20", the stage EXTRACTING, the drink, its strength and size, and CANCEL](media/coffee-4.png)

The finished cup lands: it fades in, grows and drops into place, with `crui::animate` on the photo's style. Steam rises over it in three wisps of one mask, tinted by its look, and after ten seconds the machine shows the drinks again.

![Step 4: the finished cappuccino with steam over it, READY, its name, "180 mL · Medium · 3.10 €", "Back to the drinks in 10 s", and NEW DRINK](media/coffee-4-enjoy.png)

See [Tasks](tasks.md), [Animation](animation.md) and [Swipes, holds and drags](gestures.md).

## 5. A design system

The machine takes Signal's colours instead of copying them. Its token file names Signal's tokens, `"{color.surface}"`, and the program reads it over Signal's day file and over its dark file: two designs of one shape. A look with a colour is a mode look, `.look = crui::mode_look<"tile">`, which takes its colours from the design of the display's mode.

<!-- snippet: examples/coffee/5-design/design.hpp -->
```cpp
#pragma once

// The design of the program: its token file, named once, read over Signal's day file and over its
// dark file. The colours of the looks name Signal's ("{color.surface}"), so the token file holds
// none, and each look that has a colour follows the mode (crui::mode_look). main.cpp and each
// font_*.cpp include it; it holds no font file, so a file that includes it draws nothing.

#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/signal.hpp>

namespace coffee {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok      = crui::tokens_over<tokens_json, crui::signal::day_document>;
constexpr auto tok_dark = crui::tokens_over<tokens_json, crui::signal::dark_document>;

struct day_design {};
struct dark_design {};

}  // namespace coffee

// The looks read the day reading; a mode look reads both, in the order of the modes.
template <>
inline constexpr crui::design_of<decltype(coffee::tok)> crui::design<crui::override>{
  .tokens = coffee::tok
};
template <>
inline constexpr crui::design_of<decltype(coffee::tok)> crui::design<coffee::day_design>{
  .tokens = coffee::tok
};
template <>
inline constexpr crui::design_of<decltype(coffee::tok_dark)> crui::design<coffee::dark_design>{
  .tokens = coffee::tok_dark
};
template <>
inline constexpr crui::mode_designs_of<coffee::day_design, coffee::dark_design>
  crui::mode_designs<crui::override>{};
```

Design tools read the same pair through `tokens.resolver.json` beside the token file.

The icons arrive: a tick on the chosen tile and before READY, a chevron on BACK, and minus and plus on the steppers. An icon is a character of Phosphor's font, drawn, like every font, in a file of its own.

<!-- snippet: examples/coffee/5-design/main.cpp icons -->
```cpp
// A stepper: -, what is set, +. A button that can go no further is disabled.
constexpr auto stepper(
  const crui::dependency auto& at_least, const crui::dependency auto& at_most,
  crui::tree_handler auto less, crui::tree_handler auto more, crui::tree_node auto shown
) {
  return crui::group(
    {.style = crui::look<"stepper">},
    crui::button(
      {.disabled = crui::bind(at_least), .look = crui::mode_look<"square">, .on_clicked = less},
      crui::icon<"minus">({.style = small_icons})
    ),
    shown,
    crui::button(
      {.disabled = crui::bind(at_most), .look = crui::mode_look<"square">, .on_clicked = more},
      crui::icon<"plus">({.style = small_icons})
    )
  );
}
```

![Step 5: the drinks in Signal's colours, the espresso tile filled black with a tick in its corner](media/coffee-5.png)

![Step 5: the cup, with minus and plus as icons and BACK after a chevron](media/coffee-5-cup.png)

See [Design tokens](tokens.md), [Looks](looks.md) and [Icons](icons.md).

## 6. Split into files

The program of step 5 becomes files: what several screens share, a file for each page, the parts, the design, and the shell that shows the pages.

```text
6-files/
  main.cpp                 the checks and the pictures, without a window
  shell.cpp, shell.hpp     the frame and its pages
  state.hpp                what several screens share
  screens/                 one page each: drinks, cup, brewing, enjoy
  parts/                   the header, the footer, the photos
  images/                  each photo, decoded once
  design/                  the token file, its resolver, and one file for each font
  platform/window.cpp      the same machine in a window
```

A page is defined in its file and declared in its header. The shell names it in `crui::shown` without seeing its tree, so no page is compiled twice.

<!-- snippet: examples/coffee/6-files/screens/drinks.cpp page -->
```cpp
constinit const crui::page drinks_page = crui::page_of<drinks>;
```

<!-- snippet: examples/coffee/6-files/shell.cpp pages -->
```cpp
// Going on, the new page slides in from the right and the old one out to the left; going back, to
// an earlier screen of the enum, the other way. The time and the curve are the token file's.
constexpr auto slide_in =
  crui::transition({.x = {width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -width * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, width * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<screen::drinks>(drinks_page), crui::is<screen::your_cup>(cup_page),
    crui::is<screen::brewing>(brewing_page), crui::is<screen::enjoy>(enjoy_page)
  )
);
```

Two pages show the photos of the drinks, so each photo is decoded once, in `images/image_<drink>_72.cpp`, and both name it with `crui::image_of`:

<!-- snippet: examples/coffee/6-files/parts/photos.hpp photos -->
```cpp
constexpr decltype(crui::image_of<"espresso-72">) photos[] = {
  crui::image_of<"espresso-72">,
  crui::image_of<"lungo-72">,
  crui::image_of<"cappuccino-72">,
  crui::image_of<"latte-72">,
};
```

The pictures are those of step 5, byte for byte.

See [Where a tree lives](mounting.md), [Images](images.md) and [Fonts](fonts.md).

## 7. A service page

The service page lies above the drinks: the gear and a swipe down open it, and it comes down from the top with transitions of its own. Each row ends in its control. The rows scroll, and the last of them, Display, switches the display between day and dark.

<!-- snippet: examples/coffee/7-service/screens/service.cpp service -->
```cpp
// The brightness of the screen, in tenths, and whether the machine saves power when idle.
constexpr crui::counter dimmest{1};
constexpr crui::counter brightest{10};

constinit crui::state bright{crui::counter{7}};
constinit crui::state eco{true};

void darker() { bright = crui::counter{std::max(dimmest.value, bright.get().value - 1)}; }
void brighter() { bright = crui::counter{std::min(brightest.value, bright.get().value + 1)}; }

// A row: the name of the setting, and its control at the end.
constexpr auto row(const char* name, crui::tree_node auto control) {
  return crui::group(
    {.look = crui::mode_look<"row">}, crui::label({.text = name, .style = body_text}), control
  );
}

// What a row says of its setting, and the chevron that opens its page.
constexpr auto value_then_page(const char* strong, const char* rest) {
  return crui::group(
    {.size = {crui::size_content, crui::size_content}, .look = crui::mode_look<"row-value">},
    crui::label({.text = strong, .look = crui::mode_look<"row-strong">, .style = fact_text}),
    crui::label({.text = rest, .style = body_text}),
    crui::group({.look = crui::mode_look<"go">}, crui::icon<"caret-right">({.style = small_icons}))
  );
}

constexpr auto brightness_control = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"mini">},
  crui::button(
    {.look = crui::mode_look<"flat-square">, .on_clicked = &darker},
    crui::icon<"minus">({.style = small_icons})
  ),
  crui::bar(
    {.range = {0, brightest.value}, .value = crui::bind(bright), .look = crui::mode_look<"track">}
  ),
  crui::button(
    {.look = crui::mode_look<"flat-square">, .on_clicked = &brighter},
    crui::icon<"plus">({.style = small_icons})
  )
);

// The mode as two segments, DAY and DARK: the one of the display's mode is checked, as the chosen
// tile is.
template <crui::signal::mode M>
constinit crui::computed in_mode{[](crui::signal::mode m) { return m == M; }, mode};

template <crui::signal::mode M>
constexpr auto segment(const char* text) {
  return crui::button(
    {.checked    = crui::bind(in_mode<M>),
     .look       = crui::mode_look<"choice">,
     .on_clicked = [] { mode = M; }},
    crui::label({.text = text, .style = label_text})
  );
}

constexpr auto mode_control = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"choices">},
  segment<crui::signal::mode::day>("DAY"), segment<crui::signal::mode::dark>("DARK")
);

// Five rows are more than the page holds: they scroll up and down, and a sideways drag is still a
// swipe.
constexpr auto rows = crui::group(
  {.scroll_dir = "ver", .scrollbar_mode = "off", .style = crui::look<"rows">},
  row("Descale", value_then_page("12 days", "left")),
  row("Water hardness", value_then_page("3", "of 5")), row("Brightness", brightness_control),
  row(
    "Eco mode",
    crui::toggle(
      {.checked = crui::bind(eco), .ext_click_area = 8, .look = crui::mode_look<"switch">}
    )
  ),
  row("Display", mode_control)
);

// A swipe right does what BACK does.
void service_swiped(crui::swipe way) {
  if (way == crui::swipe::right) go<screen::drinks>();
}

constexpr auto service = crui::group(
  {.scroll_dir = "none", .look = crui::mode_look<"page">, .on_swiped = &service_swiped},
  header("SERVICE"), rows, footer(back("BACK", &go<screen::drinks>), nothing)
);
```

The program names both themes, and the compiler checks in each that every text can be read:

<!-- snippet: examples/coffee/7-service/state.hpp themes -->
```cpp
// The looks that the display changes between: the compiler checks with each that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::day, crui::signal::dark>;
```

The mode is a state. The display follows it with Signal's day and dark themes, and every mode look follows with them:

<!-- snippet: examples/coffee/7-service/state.hpp mode -->
```cpp
// Day or dark: the display follows it, and so does every look with a colour.
inline constinit crui::state mode{crui::signal::mode::day};
```

<!-- snippet: examples/coffee/7-service/main.cpp follow -->
```cpp
  crui::display display{app, frame, crui::signal::day};
  display.follow(coffee::mode, {crui::signal::day, crui::signal::dark});
```

The program's settings are one file, `cppreflectui.json`. It keeps the image limit of step 4, and forbids what the machine does not need: threads and floating point.

<!-- snippet: examples/coffee/7-service/cppreflectui.json -->
```json
{
  "$schema": "https://raw.githubusercontent.com/CppReflectUI/CppReflectUI/main/docs/reference/cppreflectui-settings.schema.json",
  "allow": {"threads": false, "floating_point": false},
  "limits": {"compile_time_image": {"value": 20736, "unit": "px"}}
}
```

![Step 7: the service page: Descale, Water hardness, Brightness and Eco mode, each ending in its control, and BACK](media/coffee-7-service.png)

![Step 7: the rows scrolled to Display, DAY chosen](media/coffee-7-service-display.png)

![Step 7: the same rows in the dark mode, DARK chosen](media/coffee-7-service-dark.png)

See [Themes](themes.md), [Looks](looks.md) and [Settings](settings.md).

## What comes next

- Run the machine in a window: build with `-DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON` and start `coffee_7_window`.
- A page that follows the finger while it is dragged is planned; the [status page](https://cppreflectui.github.io/status.html) lists it, with what else is planned.
