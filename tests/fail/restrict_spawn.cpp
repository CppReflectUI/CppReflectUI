// A part of CppReflectUI that needs allocation, in a project that does not allow it.
#include <lv/config.hpp>

template <>
inline constexpr lv::config lv::cfg<lv::override>{.allow = {.allocation = false}};

#include <lv/lv.hpp>

lv::task<> work() { co_return; }

void use() {
  lv::spawn(work());
}
