// A file that includes <crui/crui.hpp> and names nothing. It is compiled under the operation
// limit cppreflectui_include_only_ops (tests/CMakeLists.txt): a header that scans LVGL's names or the
// global namespace where it is read, in every file, does far more in one evaluation than that.
#include <crui/crui.hpp>

int main() { return 0; }
