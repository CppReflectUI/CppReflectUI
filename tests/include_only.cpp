// A file that includes <crui/crui.hpp> and names nothing of it. It is compiled under the operation
// limit cppreflectui_include_only_ops (tests/CMakeLists.txt): a header that scans LVGL's names or the
// global namespace where it is read, in every file, does far more in one evaluation than that.
#include <crui/crui.hpp>

// In the library's own namespace a | between two enumerators of LVGL asks each | of ours whether it takes them.
// They say no without making the style type and its members.
namespace crui::detail {
constexpr int every_event_first = LV_EVENT_ALL | LV_EVENT_PREPROCESS;
}  // namespace crui::detail

int main() { return crui::detail::every_event_first == 0; }
