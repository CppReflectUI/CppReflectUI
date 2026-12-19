# Writes OUTPUT, the header of LVGL's struct sizes, from the text in the object file OBJECT
# (lib/page_memory/page_sizes_probe.hpp). Run with cmake -P.
file(STRINGS "${OBJECT}" found REGEX "crui-sizes .* end")
string(REGEX MATCH "crui-sizes [a-z0-9_= ]* end" text "${found}")
if(NOT text)
  message(FATAL_ERROR "CPPREFLECTUI_PAGE_MEMORY: ${OBJECT} holds no sizes of LVGL's structs")
endif()
string(REGEX MATCHALL "[a-z0-9_]+=[0-9]+" entries "${text}")
set(rows "")
foreach(entry IN LISTS entries)
  string(REPLACE "=" ";" pair "${entry}")
  list(GET pair 0 name)
  list(GET pair 1 bytes)
  if(name STREQUAL "spec_attr")
    set(spec_attr "${bytes}")
  else()
    string(APPEND rows "    {\"${name}\", ${bytes}},\n")
  endif()
endforeach()
file(WRITE "${OUTPUT}" "// Written by CppReflectUI's build from LVGL's structs: change the list in lib/page_memory, not this file.
#include <crui/detail/page_sizes.hpp>

template <>
inline constexpr crui::detail::widget_size crui::detail::widget_sizes<crui::override>[] = {
${rows}};

template <>
inline constexpr std::size_t crui::detail::spec_attr_size<crui::override> = ${spec_attr};
")
