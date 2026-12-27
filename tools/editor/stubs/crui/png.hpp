#pragma once

// Editor stub of crui/png.hpp: a widget, or a whole screen, as a PNG picture.

#include <crui/display.hpp>
#include <crui/view.hpp>

#include <cstdint>
#include <expected>
#include <vector>

namespace crui {

/// Why a picture could not be made or written.
enum class png_error {
  no_picture,    // LVGL could not draw the widget: it has no size, or memory ran out
  cannot_write,  // the file could not be opened or written
  file_exists,   // write_new_png: there is a file, or a link, of that name already
};

/// The widget `what` and its children as the bytes of a PNG file.
std::expected<std::vector<std::uint8_t>, png_error> encode_png(obj what);

/// Writes the widget `what` and its children to a PNG file at `path`. A file that
/// is there already is replaced.
std::expected<void, png_error> write_png(obj what, const char* path);

/// What a display drew into `shown`, as the bytes of a PNG file: the picture the display showed last.
template <std::int32_t Width, std::int32_t Height>
std::vector<std::uint8_t> encode_png(const frame<Width, Height>& shown) { __builtin_unreachable(); }

/// Writes what a display drew into `shown` to a PNG file at `path`.
template <std::int32_t Width, std::int32_t Height>
std::expected<void, png_error> write_png(const frame<Width, Height>& shown, const char* path) {
  __builtin_unreachable();
}

/// The same, for a name that comes from outside: it only ever makes a new file.
std::expected<void, png_error> write_new_png(obj what, const char* path);

}  // namespace crui
