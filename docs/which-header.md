# Which header

`<crui/crui.hpp>` is the core of CppReflectUI: the application, displays, trees and widgets, views, states, styles, design tokens, tasks, animations, options and units. A feature that would cost every file compile time has a header of its own. `<crui/all.hpp>` includes the core and all of them.

```cpp
#include <crui/crui.hpp>    // the core
#include <crui/list.hpp>  // and crui::list, because this file shows a list
```

A file that includes `<crui/all.hpp>` compiles about <!-- number: measured.derived.all_extra_g|1 -->5.0<!-- /number --> G instructions slower (measured <!-- number: measured.date -->2026-12-02<!-- /number -->) than one that includes `<crui/crui.hpp>`, before it makes a widget. The examples include exactly what they use; the quick start and the code on these pages include `<crui/all.hpp>`.

## The headers and their names

The table is written from what each header declares, read by reflection (`docs/reference/headers.json`).

<!-- headers: begin -->
| Header | Names |
|---|---|
| `<crui/collage.hpp>` | `crui::collage`, `crui::collage_line`, `crui::collage_options`, `crui::collage_pictures`, `crui::collage_stroke` |
| `<crui/color_rule.hpp>` | `crui::color_kept`, `crui::color_rule`, `crui::lightness_inverted` |
| `<crui/encoded_image.hpp>` | `crui::encoded_image` |
| `<crui/encoder.hpp>` | `crui::encoder`, `crui::encoder_feed`, `crui::encoder_feeder`, `crui::most_encoder_samples`, `crui::turned` |
| `<crui/font.hpp>` | `crui::ascii_plus`, `crui::face_file`, `crui::font`, `crui::latin1`, `crui::latin1_plus`, `crui::sized_font`, `crui::typeface` |
| `<crui/gesture.hpp>` | `crui::against_finger`, `crui::drag_options`, `crui::drag_speed`, `crui::dragged`, `crui::hold`, `crui::per_second`, `crui::swiped`, `crui::with_finger`, `crui::with_pinch`, `crui::with_twist` |
| `<crui/icons.hpp>` | `crui::glyph`, `crui::glyphs`, `crui::icon` |
| `<crui/image.hpp>` | `crui::decoded_image`, `crui::image_file`, `crui::image_object`, `crui::image_of`, `crui::mask_file` |
| `<crui/keep.hpp>` | `crui::keep_options`, `crui::keeper`, `crui::kept_store`, `crui::state_between` |
| `<crui/list.hpp>` | `crui::each`, `crui::each_visible`, `crui::list`, `crui::list_error`, `crui::row_view`, `crui::visible_options` |
| `<crui/look.hpp>` | `crui::design`, `crui::design_of`, `crui::draw`, `crui::drawn_font`, `crui::font_object`, `crui::font_of`, `crui::look`, `crui::look_of` |
| `<crui/mode_look.hpp>` | `crui::mode_designs`, `crui::mode_designs_of`, `crui::mode_look` |
| `<crui/navigator.hpp>` | `crui::navigator`, `crui::swipe_from` |
| `<crui/one_of.hpp>` | `crui::held`, `crui::not_mounted`, `crui::one_of` |
| `<crui/painted.hpp>` | `crui::copy_turned`, `crui::painted`, `crui::painted_line`, `crui::placement` |
| `<crui/pixels.hpp>` | `crui::pixel_room`, `crui::pixel_writer`, `crui::pixels` |
| `<crui/pointer.hpp>` | `crui::contact`, `crui::gesture_limits`, `crui::gesture_settings`, `crui::most_pointer_samples`, `crui::pointer`, `crui::pointer_feed`, `crui::pointer_feeder`, `crui::pointer_sample`, `crui::pressed`, `crui::released` |
| `<crui/repeat.hpp>` | `crui::caption`, `crui::field`, `crui::for_each`, `crui::for_each_field`, `crui::like`, `crui::name_of`, `crui::repeat_part` |
| `<crui/resolver.hpp>` | `crui::resolved_tokens` |
| `<crui/runtime.hpp>` | `crui::load_error`, `crui::load_failure`, `crui::runtime` |
| `<crui/scaled_font.hpp>` | `crui::scaled_font` |
| `<crui/screen_rest.hpp>` | `crui::attention`, `crui::rest_options`, `crui::rest_when`, `crui::screen_hold`, `crui::screen_light`, `crui::screen_rest` |
| `<crui/shown.hpp>` | `crui::page`, `crui::page_of`, `crui::shown`, `crui::transition`, `crui::when` |
| `<crui/theme.hpp>` | `crui::theme` |
| `<crui/touch.hpp>` | `crui::touch`, `crui::touch_feed`, `crui::touch_feeder` |
| `<crui/list.hpp>` | `crui::bind(&row::field)`: a field of a row |
<!-- headers: end -->

These are not in `<crui/all.hpp>`, because they are a platform, a design system, a tool or a large file, and each is included by itself:

| Header | What it is |
|---|---|
| `<crui/signal.hpp>`, `<crui/signal_type.hpp>`, `<crui/signal_fonts.hpp>`, `<crui/signal_lamps.hpp>`, `<crui/signal_motion.hpp>`, `<crui/signal_gesture.hpp>` | Signal, the design system of the examples: its themes, its fonts (drawn in each file, or linked once from `cppreflectui::signal_type`), its lamp colours, its durations and easings, its gesture limits |
| `<crui/icons_font.hpp>` | The file of the icon font, `crui::icons::phosphor_bold_ttf`: a font file of 490 KB, which only the file that draws the font includes |
| `<crui/host.hpp>` | The operating system's clock |
| `<crui/ui_scheduler.hpp>` | Work posted from other threads |
| `<crui/mcp.hpp>` | The agent kit's server |
| `<crui/png.hpp>` | A screen written as a PNG file |

## When a header is missing

For a template or a function of an opt-in header, the compiler names the header itself:

```text
error: static assertion failed: crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>
```

`crui::list`, `crui::each`, `crui::for_each`, `crui::for_each_field`, `crui::look`, `crui::mode_look`, `crui::image_file`, `crui::image_of`, `crui::mask_file`, `crui::encoded_image`, `crui::runtime`, `crui::resolved_tokens`, `crui::one_of`, `crui::shown`, `crui::when`, `crui::swiped`, `crui::hold` and `crui::pointer` say so on the error line. For `crui::theme({...})` GCC says `no matching function for call to 'theme(<brace-enclosed initializer list>)'`, and the note below it quotes the line `crui::theme is in <crui/theme.hpp>`.

A class that is no template (`crui::scaled_font`, `crui::typeface`, `crui::pointer_feed`, `crui::pixel_writer`) cannot be declared without its header, and a rule for colours (`crui::lightness_inverted`, `crui::color_kept`) is one plain function, so for them the compiler says only that the name does not exist. These are the messages, and what to add:

| The message | Add |
|---|---|
| GCC: `'scaled_font' is not a member of 'crui'` | the header of `crui::scaled_font` in the table above, here `<crui/scaled_font.hpp>` |
| GCC: `'typeface' is not a member of 'crui'` | `<crui/font.hpp>` |
| GCC: `no matching function for call to 'bind(int track::*, ...)'` | `<crui/list.hpp>`: a field of a row |
| Clang, in the editor: `no template named 'list' in namespace 'crui'` | the header of the name, from the table |
| Clang, in the editor: `no member named 'theme' in namespace 'crui'` | the header of the name, from the table |

Any of these messages for a name `crui::X` means: find `crui::X` in the table and include its header.

## The build says which header

A program that takes CppReflectUI through CMake (`FetchContent`, `add_subdirectory`) gets a check of its includes with no line of its own. Before a target links, every file of it that names something of CppReflectUI is read, and a missing header stops the build with the line:

```text
src/parts.hpp:4: crui::list needs #include <crui/list.hpp>
```

It checks the headers of the program that a file includes with quotes too, skips comments and strings, and reads a file again only when it, or a header it includes, changes. `-DCPPREFLECTUI_CHECK_INCLUDES=OFF` turns it off; `cppreflectui_check_includes(target)` checks one target when it is off. It needs Python 3; without it CMake says so and the build goes on.

The check does not read the headers of a dependency: of a target that was imported, or that lies in ESP-IDF's tree or in a directory a package manager fills (`_deps`, `managed_components`). An include of one is still found. A project with another SDK names its place: `-DCPPREFLECTUI_DEPENDENCY_DIRS=/opt/sdk`.

## The editor says which header

With [editor support](editor-support.md), the editor marks the line with the same text as the compiler: `crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>`. clangd reads it from the stubs, so it shows at once.

For a class that is no template (`crui::scaled_font`, `crui::typeface`, `crui::pointer_feed`), clangd offers a quick fix at the name instead: `Include <crui/scaled_font.hpp> for symbol crui::scaled_font`. It finds the header in its index of CppReflectUI, which it builds in the background the first time it opens the project.

## By hand

`tools/check_includes.py` finds every such name in a list of files and says which header it needs:

```sh
python3 tools/check_includes.py src/main.cpp src/parts.hpp
# src/main.cpp:12: crui::list needs #include <crui/list.hpp>
```

It reads the headers of the program that the files include with quotes, and skips comments and strings. It uses only the Python standard library.

## For an agent

The plugin of this repository has a skill, [skills/write-ui](../skills/write-ui/SKILL.md), that sends an agent to this page when a name is missing. An agent without the plugin reads this page in `llms.txt`: the message `main.cpp:12: crui::list needs #include <crui/list.hpp>` is to be followed as it stands.
