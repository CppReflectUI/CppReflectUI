// A template or a function of an opt-in header, used with crui/crui.hpp alone: the diagnostic names
// the header. Read by Clang with the editor stubs only (the test editor_missing_header); GCC gives
// the same text with CppReflectUI's own headers (tests/fail/missing_header_*.cpp).
#include <crui/crui.hpp>

namespace missing_header {

struct track {
  int id;
};

enum class mode { a, b };

constexpr int items[] = {1, 2};
constexpr unsigned char png[] = {1, 2, 3};
constexpr auto a = crui::label();
constexpr auto b = crui::button();

// expected-error@*:* {{crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>}}
crui::list<track, 4> tracks;

// expected-error@+1 {{crui::each is in <crui/list.hpp>: add #include <crui/list.hpp>}}
auto rows = crui::each(items, &track::id);

// expected-error@+1 {{crui::each_visible is in <crui/list.hpp>: add #include <crui/list.hpp>}}
auto window = crui::each_visible(items, 0, 0);

// expected-error@+1 {{crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>}}
auto by_mode = crui::for_each<mode>([]<mode M> { return crui::label(); });

// expected-error@+1 {{crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>}}
auto by_item = crui::for_each<items>([]<int I> { return crui::label(); });

// expected-error@+1 {{crui::for_each_field is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>}}
auto by_field = crui::for_each_field<track>([]<auto F> { return crui::label(); });

// expected-error@+1 {{crui::theme is in <crui/theme.hpp>: add #include <crui/theme.hpp>}}
auto styles = crui::theme({});

// expected-error@*:* {{crui::look is in <crui/look.hpp>: add #include <crui/look.hpp>}}
auto card = crui::look<"queue.card">;

// expected-error@*:* {{crui::image_file is in <crui/image.hpp>: add #include <crui/image.hpp>}}
auto picture = crui::image_file<png>;

// expected-error@*:* {{crui::mask_file is in <crui/image.hpp>: add #include <crui/image.hpp>}}
auto mask = crui::mask_file<png>;

constexpr char resolver[] = "{}";
constexpr crui::token_files files{};
// expected-error@*:* {{crui::resolved_tokens is in <crui/resolver.hpp>: add #include <crui/resolver.hpp>}}
auto resolved = crui::resolved_tokens<resolver, files>;

// expected-error@*:* {{crui::encoded_image is in <crui/encoded_image.hpp>: add #include <crui/encoded_image.hpp>}}
auto encoded = crui::encoded_image<png>;

// expected-error@*:* {{crui::pixel_room is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>}}
crui::pixel_room<8, 8> room;

// expected-error@*:* {{crui::pixels is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>}}
constexpr auto picture_bytes = sizeof(crui::pixels<8, 8>);

// expected-error@*:* {{crui::runtime is in <crui/runtime.hpp>: add #include <crui/runtime.hpp>}}
crui::runtime<"obj", "label"> document;

// expected-error@*:* {{crui::one_of is in <crui/one_of.hpp>: add #include <crui/one_of.hpp>}}
crui::one_of<a, b> slot;

// expected-error@*:* {{crui::pointer is in <crui/pointer.hpp>: add #include <crui/pointer.hpp>}}
void mouse(crui::display& display) { crui::pointer pointer{display}; }

// expected-error@*:* {{crui::touch is in <crui/touch.hpp>: add #include <crui/touch.hpp>}}
void panel(crui::display& display) { crui::touch touch{display}; }

constinit crui::state<mode> current_mode{mode::a};
constinit crui::state<bool> flag{false};

// expected-error@+1 {{crui::shown is in <crui/shown.hpp>: add #include <crui/shown.hpp>}}
auto by_mode_node = crui::shown(current_mode);

// expected-error@+1 {{crui::when is in <crui/shown.hpp>: add #include <crui/shown.hpp>}}
auto while_flag = crui::when(flag);

// expected-error@+1 {{crui::swiped is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>}}
auto next_swipe = crui::swiped<crui::swipe::left>(crui::obj{nullptr});

// expected-error@+1 {{crui::hold is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>}}
auto next_hold = crui::hold(crui::obj{nullptr}, crui::duration{1000});
// expected-error@+1 {{crui::dragged is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>}}
auto next_drag = crui::dragged(crui::obj{nullptr});

// expected-error@*:* {{crui::is<...>(tree) is an arm of crui::shown, in <crui/shown.hpp>: add #include <crui/shown.hpp>}}
auto an_arm = crui::is<mode::a>(a);

}  // namespace missing_header
