#include <crui/gesture.hpp>
#include <crui/crui.hpp>

// A swipe is waited for on a view of a widget, not on a number.
crui::task<> wait() {
  co_await crui::swiped(3);
}
