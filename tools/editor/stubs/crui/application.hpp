#pragma once

// Editor stub of crui/application.hpp: LVGL's lifetime as an object, and its loop.

#include <crui/units.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>

namespace crui {

/// LVGL's own heap, in bytes. All zero when LVGL is built to use another allocator.
struct heap_use {
  std::size_t total = 0;
  std::size_t used = 0;
  std::size_t largest_free = 0;  // the largest block that can still be allocated
  std::size_t blocks = 0;        // how many blocks are in use
};

/// Something an application's loop drives: it is polled before each step.
template <class S>
concept loop_source = std::is_class_v<S> && requires(S& s) { s.poll(); };

/// A source that can also wait: until the next step is due, or an event arrives.
template <class S>
concept waiting_loop_source = loop_source<S> && requires(S& s, duration due) { s.wait(due); };

/// LVGL starts when the application is made, and stops when it goes out of scope.
/// Declare it first. There is one at a time.
/// The memory of LVGL's heap, of the size LVGL was built with, in a build with CPPREFLECTUI_PROGRAM_HEAP:
/// [[gnu::section(".ext_ram.bss")]] constinit crui::lvgl_heap heap;
struct lvgl_heap {
  unsigned char bytes[1]{};
};

namespace detail {
struct given_heap {
  given_heap() = default;
  given_heap(lvgl_heap&) {}
  given_heap(const lvgl_heap&&) = delete("crui: LVGL uses the heap as long as the application: give it a variable of static storage");
};
}  // namespace detail

class application {
 public:
  /// Where the time comes from, and what the loop does while it waits.
  struct options {
    /// The time since the program started. Without it, the program calls advance().
    duration (*clock)() = nullptr;
    /// What run() does while nothing is due for the given time.
    void (*idle)(duration) = nullptr;
    /// LVGL's heap, in a build with CPPREFLECTUI_PROGRAM_HEAP: .heap = heap.
    detail::given_heap heap{};
  };

  /// No clock: the program says how much time passed, with advance().
  application();
  /// With a clock: crui::application app{crui::host}, or {{.clock = &since_start}}.
  explicit application(options how);
  application(const application&) = delete;
  application& operator=(const application&) = delete;
  ~application();

  /// Tells LVGL that `passed` has gone by. Safe to call from an interrupt.
  void advance(duration passed);
  /// Runs what is due now: timers, animations, input, drawing.
  /// Returns the time until something is due again.
  duration step();
  /// Steps until quit() is called. Returns the result given to quit().
  int run();
  /// How much of LVGL's heap is in use now.
  heap_use heap() const;
  /// Ends run() after the step that is running. Call it from a handler or a task.
  void quit(int result = 0);
};

/// The link that makes `Source` a part of the application's loop: a member of the source.
/// It joins in its constructor and leaves in its destructor.
template <class Source>
class in_loop {
 public:
  in_loop(application&, Source&)
    requires loop_source<Source>
  {}
  in_loop(application&&, Source&) = delete;
  in_loop(const in_loop&) = delete;
  in_loop& operator=(const in_loop&) = delete;
  /// Whether the source is in a loop: false once its application has ended.
  bool joined() const noexcept { __builtin_unreachable(); }
};

}  // namespace crui
