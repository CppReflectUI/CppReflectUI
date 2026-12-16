#pragma once
// The sizes of LVGL's widget structs, written as one text into the object file of the probe that includes this. The
// build reads the text from the object file (cmake/page_sizes.cmake), so no program is run: it also works when the
// target is another machine. This file and the probes are the only ones that read LVGL's private header.

#include <lvgl/lvgl.h>
#include <src/lvgl_private.h>

#include <array>
#include <cstddef>
#include <string_view>

// 0 for a widget that LVGL leaves out of this build: its struct is declared and not defined.
template <class T>
consteval std::size_t size_of_complete() {
  if constexpr (requires { sizeof(T); })
    return sizeof(T);
  else
    return 0;
}

struct widget {
  std::string_view name;
  std::size_t bytes;
};

using sizes_text = std::array<char, 2048>;

consteval void put(sizes_text& text, std::size_t& at, std::string_view piece) {
  for (char c : piece) text[at++] = c;
}

consteval void put_size(sizes_text& text, std::size_t& at, std::string_view name, std::size_t bytes) {
  char digits[20]{};
  std::size_t n = 0;
  do digits[n++] = static_cast<char>('0' + bytes % 10);
  while ((bytes /= 10) != 0);
  put(text, at, " ");
  put(text, at, name);
  put(text, at, "=");
  while (n > 0) text[at++] = digits[--n];
}

// "crui-sizes spec_attr=N obj=N ... end"
template <std::size_t N>
consteval sizes_text text_of(const widget (&list)[N]) {
  sizes_text text{};
  std::size_t at = 0;
  put(text, at, "crui-sizes");
  put_size(text, at, "spec_attr", sizeof(lv_obj_spec_attr_t));
  for (const widget& w : list) put_size(text, at, w.name, w.bytes);
  put(text, at, " end");
  return text;
}
