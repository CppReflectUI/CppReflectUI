#pragma once

// Coroutines on LVGL's loop: write a sequence of UI steps as straight code.
//
//   crui::task<> count_clicks(crui::view<"button"> button) {
//     for (;;) {
//       co_await button.next().clicked;
//       co_await crui::sleep(100 * crui::ms);
//       ++clicks;
//     }
//   }
//
//   crui::spawn(count_clicks(button));
//   crui::spawn(blink(lamp), panel);     // ends with the panel, though it never waits for it
//
// What can be awaited:
//   view.next().clicked      one event of a widget (any LVGL event, by name)
//   crui::sleep(300 * crui::ms)  a time span
//   crui::changed(state)       the next change of a state; gives the new value
//   another crui::task<T>      gives its result
//   crui::animate(...)         an animation of a widget's property: see crui/animate.hpp
//   crui::first(...)           whichever of several comes first; see below
//
// A deleted widget cancels the task. A task started with crui::spawn(work, owner)
// belongs to `owner` from the start. Any task is also tied to a widget once it has
// waited for an event of it: when the widget is deleted, the task ends, whatever it
// is doing at that moment. Its frame is destroyed and the destructors
// of its local objects run. So the loop above needs no exit condition, and a task
// never wakes up to a widget that is gone.
// To react to the deletion instead, wait for it: view.next().gone.
//
// Everything runs on the UI thread, inside lv_timer_handler(): a coroutine resumes
// in the event, timer or observer callback it was waiting for. Nothing here is
// thread-safe, like LVGL itself.
//
// A coroutine frame is allocated with lv_malloc. If that fails, the task is empty
// and crui::spawn returns false; no exception is thrown.

#include <crui/detail/deferred.hpp>
#include <crui/detail/settings.hpp>
#include <crui/events.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>
#include <crui/view.hpp>

#include <array>
#include <coroutine>
#include <cstdint>
#include <cstring>
#include <exception>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace crui {

namespace detail {
// What a task can give back: nothing, or a value that can be moved out of it.
template <class T>
concept task_result = std::is_void_v<T> || (std::movable<T> && std::default_initializable<T>);
}  // namespace detail

template <detail::task_result T = void>
class task;

// Starting a task: see below. O only delays reading the project's settings until a task is
// started, because a task's frame is taken from the heap.
template <class O = override>
bool spawn(task<void> work) noexcept;
template <class O = override>
bool spawn(task<void> work, obj owner);

namespace detail {

struct task_promise_base;
inline void cancel(task_promise_base* waiting) noexcept;

template <lv_event_code_t Code>
struct event_source;
using deletion_source = event_source<LV_EVENT_DELETE>;
inline void deletion_seen(deletion_source* wait);

// A widget that a spawned task depends on. Deleting the widget cancels the task, or
// ends the task's wait for that deletion.
struct widget_watch {
  lv_obj_t* widget;            // null once the widget was deleted
  lv_event_dsc_t* on_delete;   // the handler of the deletion, as long as the widget exists
  deletion_source* gone_wait;  // the task's wait for the deletion, if it waits for it
  task_promise_base* task;
  widget_watch* next;
};

// What a resume in progress needs to know afterwards, kept on the resumer's stack
// because the task's frame may be gone by then.
struct resume_state {
  bool frame_destroyed = false;  // the task finished and freed itself
  bool cancel_requested = false; // the task must end once it is suspended again
};

// The frame of a coroutine that does nothing: what a task hands control to when nobody waits
// for it. A frame begins with its resume and its destroy function, and both get the frame.
// std::noop_coroutine is not used: libstdc++ gives its functions no parameter, and a target
// that checks the type of an indirect call, such as WebAssembly, stops the program there.
struct idle_frame {
  static void nothing(void*) {}
  void (*resume)(void*) = nothing;
  void (*destroy)(void*) = nothing;
};
inline constinit idle_frame idle_frame_of_tasks{};

// Control given to this handle returns to whoever resumed the task.
inline std::coroutine_handle<> idle() noexcept {
  return std::coroutine_handle<>::from_address(&idle_frame_of_tasks);
}

struct task_promise_base {
  resume_state* running = nullptr;         // set on the spawned task while its code runs
  std::coroutine_handle<> continuation{};  // who awaits this task, if anyone
  std::coroutine_handle<> self{};          // this task's own frame
  task_promise_base* parent = nullptr;     // the promise of who awaits this task
  widget_watch* watches = nullptr;         // the widgets this spawned task depends on
  bool detached = false;                   // started by crui::spawn: frees itself

  task_promise_base() = default;
  task_promise_base(const task_promise_base&) = delete;
  task_promise_base& operator=(const task_promise_base&) = delete;

  ~task_promise_base() {
    if (running != nullptr) running->frame_destroyed = true;
    while (watches != nullptr) {
      widget_watch* w = watches;
      watches = w->next;
      if (w->widget != nullptr && w->on_delete != nullptr)
        lv_obj_remove_event_dsc(w->widget, w->on_delete);
      lv_free(w);
    }
  }

  static void* operator new(std::size_t size) noexcept { return lv_malloc(size); }
  static void operator delete(void* frame) noexcept { lv_free(frame); }
  static void operator delete(void* frame, std::size_t) noexcept { lv_free(frame); }

  std::suspend_always initial_suspend() noexcept { return {}; }

  struct final_awaiter {
    bool await_ready() const noexcept { return false; }
    template <class Promise>
    std::coroutine_handle<> await_suspend(std::coroutine_handle<Promise> finished) const noexcept {
      const std::coroutine_handle<> next = finished.promise().continuation;
      if (finished.promise().detached) finished.destroy();
      return next ? next : idle();
    }
    void await_resume() const noexcept {}
  };
  final_awaiter final_suspend() noexcept { return {}; }

  // The library is built to work without exceptions; one that escapes a task ends the program.
  [[noreturn]] void unhandled_exception() noexcept { std::terminate(); }
};

// The spawned task that `waiting` belongs to.
inline task_promise_base* root_of(task_promise_base* waiting)
  pre(waiting != nullptr)
  post(root: root != nullptr && root->parent == nullptr)
{
  while (waiting->parent != nullptr) waiting = waiting->parent;
  return waiting;
}

// What a source leaves to do once it is ended: work that runs watchers of the program, which may delete a
// widget or end a task. It runs when no source that was ended with the work is touched again.
inline deferred_queue& after_sources() {
  static constinit deferred_queue queue;
  return queue;
}

// Destroys the frame of a spawned task, and runs what its sources left.
inline void end_task(task_promise_base* root) {
  root->self.destroy();
  after_sources().drain();
}

// Ends the spawned task that `waiting` belongs to, with everything it awaits: its
// frame is destroyed, which destroys the frames of the tasks it holds.
//
// A frame must not be destroyed while its code runs. That happens when a task
// deletes a widget it has waited on. The request is then recorded, and
// resume_task() destroys the frame as soon as the task is suspended again.
//
// Whatever called this may live in one of those frames and must not touch itself
// afterwards.
inline void cancel(task_promise_base* waiting) noexcept {
  task_promise_base* root = root_of(waiting);
  if (!root->detached) return;
  if (root->running != nullptr)
    root->running->cancel_requested = true;
  else
    end_task(root);
}

// Whether the task that `waiting` belongs to is about to be ended. A task in this
// state must not start waiting for anything: it only needs to get suspended.
inline bool cancel_pending(task_promise_base* waiting) noexcept {
  const task_promise_base* root = root_of(waiting);
  return root->running != nullptr && root->running->cancel_requested;
}

// Resumes a coroutine of the spawned task that `owner` belongs to. Every resume
// goes through here, so that the task knows when its code runs.
inline void resume_task(task_promise_base* owner, std::coroutine_handle<> frame) noexcept {
  task_promise_base* root = root_of(owner);
  resume_state state{};
  root->running = &state;
  after_sources().drain();  // what the losers of crui::first left, before the task goes on
  if (!state.cancel_requested) frame.resume();
  if (state.frame_destroyed) return;  // the task finished: `root` is gone
  root->running = nullptr;
  if (state.cancel_requested) end_task(root);
}

inline void widget_deleted(lv_event_t* e) {
  auto* w = static_cast<widget_watch*>(lv_event_get_user_data(e));
  w->widget = nullptr;  // LVGL frees the widget's event list itself
  w->on_delete = nullptr;
  if (w->gone_wait != nullptr)
    deletion_seen(std::exchange(w->gone_wait, nullptr));
  else
    cancel(w->task);
}

inline widget_watch* find_watch(task_promise_base* root, lv_obj_t* widget) noexcept {
  for (widget_watch* w = root->watches; w != nullptr; w = w->next)
    if (w->widget == widget) return w;
  return nullptr;
}

// Ties the spawned task to `widget`: from now on, deleting the widget cancels the
// task, whatever it is waiting for at that moment. Returns the record, or null if
// LVGL has no memory for the record or for its handler. The task is then not tied
// to the widget, and must not wait on it.
inline widget_watch* watch(task_promise_base* waiting, lv_obj_t* widget) {
  task_promise_base* root = root_of(waiting);
  if (widget_watch* known = find_watch(root, widget)) return known;
  auto* w = static_cast<widget_watch*>(lv_malloc(sizeof(widget_watch)));
  if (w == nullptr) return nullptr;
  *w = {widget, nullptr, nullptr, root, root->watches};
  w->on_delete = lv_obj_add_event_cb(widget, &widget_deleted, LV_EVENT_DELETE, w);
  if (w->on_delete == nullptr) {
    lv_free(w);
    return nullptr;
  }
  root->watches = w;
  return w;
}

template <class T>
struct task_promise : task_promise_base {
  T value{};
  task<T> get_return_object() noexcept;
  static task<T> get_return_object_on_allocation_failure() noexcept;
  void return_value(T v) noexcept { value = std::move(v); }
  T result() noexcept { return std::move(value); }
};

template <>
struct task_promise<void> : task_promise_base {
  task<void> get_return_object() noexcept;
  static task<void> get_return_object_on_allocation_failure() noexcept;
  void return_void() noexcept {}
  void result() noexcept {}
};

// Only a coroutine of ours can wait for these things: cancelling needs its promise.
template <class P>
concept task_promise_type = std::derived_from<P, task_promise_base>;

// What co_await on a task does.
template <class T>
struct task_awaiter {
  std::coroutine_handle<task_promise<T>> frame;

  bool await_ready() const noexcept { return !frame || frame.done(); }

  template <task_promise_type P>
  std::coroutine_handle<> await_suspend(std::coroutine_handle<P> waiting) const noexcept {
    frame.promise().continuation = waiting;
    frame.promise().parent = &waiting.promise();
    if (cancel_pending(&waiting.promise())) return idle();  // just get suspended
    return frame;  // start the awaited task now
  }

  // An empty task (no memory for its frame) has no result to give.
  T await_resume() const
    pre(std::is_void_v<T> || frame)
  {
    if constexpr (std::is_void_v<T>)
      return;
    else
      return frame.promise().result();
  }
};

}  // namespace detail

// A piece of work that can wait. It starts when it is awaited or given to crui::spawn.
template <detail::task_result T>
class [[nodiscard]] task {
 public:
  using promise_type = detail::task_promise<T>;

  task() = default;
  explicit task(std::coroutine_handle<promise_type> frame) : frame_(frame) {}
  task(task&& other) noexcept : frame_(std::exchange(other.frame_, {})) {}
  task& operator=(task&& other) noexcept {
    if (this != &other) {
      destroy();
      frame_ = std::exchange(other.frame_, {});
    }
    return *this;
  }
  ~task() { destroy(); }

  // False when LVGL had no memory for the coroutine frame.
  explicit operator bool() const noexcept { return static_cast<bool>(frame_); }

  // co_await a task: run it, and continue with its result when it is done.
  detail::task_awaiter<T> operator co_await() const noexcept { return {frame_}; }

 private:
  std::coroutine_handle<promise_type> frame_{};

  void destroy() {
    if (frame_) frame_.destroy();
    frame_ = {};
  }

  template <class O>
  friend bool spawn(task<void> work) noexcept;
  template <class O>
  friend bool spawn(task<void> work, obj owner);
};

namespace detail {

template <class T>
task<T> task_promise<T>::get_return_object() noexcept {
  const auto frame = std::coroutine_handle<task_promise<T>>::from_promise(*this);
  self = frame;
  return task<T>{frame};
}
template <class T>
task<T> task_promise<T>::get_return_object_on_allocation_failure() noexcept {
  return {};
}
inline task<void> task_promise<void>::get_return_object() noexcept {
  const auto frame = std::coroutine_handle<task_promise<void>>::from_promise(*this);
  self = frame;
  return task<void>{frame};
}
inline task<void> task_promise<void>::get_return_object_on_allocation_failure() noexcept {
  return {};
}

}  // namespace detail

namespace detail {
// Why a task needs allocation, though its frame comes from LVGL's pool.
inline constexpr fixed task_frame_reason{
    " A task's frame is taken while the program runs, in a number the compiler does not know; until tasks get "
    "a fixed region of memory of their own, a program without allocation runs no task."};
}  // namespace detail

// Starts a task and lets it run on its own; its memory is freed when it finishes.
// Returns false if the task is empty (no memory for its frame).
template <class O>
bool spawn(task<void> work) noexcept {
  detail::require<^^allow_settings::allocation, O, "crui::spawn", detail::task_frame_reason>();
  if (!work) return false;
  const auto frame = std::exchange(work.frame_, {});
  frame.promise().detached = true;
  detail::resume_task(&frame.promise(), frame);
  return true;
}

// Starts a task that belongs to a widget: when `owner` is deleted, the task ends,
// whatever it is doing, and the destructors of its local objects run. Use it for work
// that goes on while a part of the screen exists and that may never wait for one of
// that part's events: a task that only sleeps, or only waits for a state.
// Returns false if the task is empty, or if LVGL has no memory to tie it to the widget;
// the task has not run then.
template <class O>
bool spawn(task<void> work, obj owner) {
  // A check in the body: GCC 16.2 reports a mismatch for pre() on a friend of a class template.
  contract_assert(owner.raw() != nullptr);
  detail::require<^^allow_settings::allocation, O, "crui::spawn", detail::task_frame_reason>();
  if (!work) return false;
  const auto frame = std::exchange(work.frame_, {});
  frame.promise().detached = true;
  if (detail::watch(&frame.promise(), owner.raw()) == nullptr) {
    frame.destroy();
    return false;
  }
  detail::resume_task(&frame.promise(), frame);
  return true;
}

namespace detail {

// ---- things to wait for ------------------------------------------------------
//
// A source can be armed with a function to call when it is done and disarmed
// before that. arm() returns false when the source is done already and will not
// call back. A source disarms itself when it is destroyed, which is what makes
// cancelling a task safe.

template <class S>
concept wait_source =
    requires(S s, void (*done)(void*), void* context, task_promise_base* owner) {
      { s.arm(done, context, owner) } -> std::same_as<bool>;
      s.disarm();
    };

// A source with what to do when it wins: view.next().clicked.then([] { ... }).
template <wait_source S, class F>
struct handled {
  S source;
  F handler;
};

template <class T>
inline constexpr bool is_handled = false;
template <class S, class F>
inline constexpr bool is_handled<handled<S, F>> = true;

// One event of a widget. Waiting for it ties the task to the widget: see watch().
template <lv_event_code_t Code>
struct event_source {
  lv_obj_t* widget = nullptr;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  lv_event_dsc_t* on_code = nullptr;

  event_source() = default;
  explicit event_source(lv_obj_t* w) : widget(w) {}
  event_source(event_source&&) = default;  // only moved before it is armed
  ~event_source() { disarm(); }

  // Not noexcept: a function with a precondition should let a violation handler throw.
  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base* owner)
    pre(widget != nullptr)  // the view is not empty
    pre(owner != nullptr)
  {
    done = done_fn;
    context = done_context;
    // Without the record that ties the task to the widget, a later deletion would
    // leave the task waiting on freed memory. So if LVGL has no memory for it, the
    // task ends here instead of waiting unprotected.
    if (watch(owner, widget) == nullptr) {
      cancel(owner);
      return true;  // stay suspended, with nothing armed, until the task is ended
    }
    on_code = lv_obj_add_event_cb(widget, &fired_cb, Code, this);
    return true;
  }

  void disarm() noexcept {
    if (on_code != nullptr) lv_obj_remove_event_dsc(widget, on_code);
    on_code = nullptr;
  }

  static void fired_cb(lv_event_t* e) {
    auto* self = static_cast<event_source*>(lv_event_get_user_data(e));
    self->disarm();
    self->done(self->context);  // may destroy this source: nothing after this line
  }
};

// The deletion of a widget: view.next().gone. While a task waits for it, deleting
// the widget does not cancel the task; the wait is done instead. The task's record of
// the widget (see watch()) reports the deletion, so arming and disarming this wait
// needs no memory beyond that record.
template <>
struct event_source<LV_EVENT_DELETE> {
  lv_obj_t* widget = nullptr;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  widget_watch* record = nullptr;  // while armed

  event_source() = default;
  explicit event_source(lv_obj_t* w) : widget(w) {}
  event_source(event_source&&) = default;  // only moved before it is armed
  ~event_source() { disarm(); }

  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base* owner)
    pre(widget != nullptr)  // the view is not empty
    pre(owner != nullptr)
  {
    done = done_fn;
    context = done_context;
    // As for any other event: without the record, the task ends here instead of
    // waiting unprotected.
    record = watch(owner, widget);
    if (record == nullptr) {
      cancel(owner);
      return true;  // stay suspended, with nothing armed, until the task is ended
    }
    record->gone_wait = this;
    return true;
  }

  // Stops waiting. The task stays tied to the widget through its record.
  void disarm() noexcept {
    if (record != nullptr && record->gone_wait == this) record->gone_wait = nullptr;
    record = nullptr;
  }

  // The widget was deleted.
  void seen() {
    record = nullptr;
    done(context);  // may destroy this source: nothing after this line
  }
};

inline void deletion_seen(deletion_source* wait) { wait->seen(); }

// A time span, with a one-shot LVGL timer.
struct sleep_source {
  std::uint32_t ms = 0;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  lv_timer_t* timer = nullptr;

  explicit sleep_source(std::uint32_t time) : ms(time) {}
  sleep_source(sleep_source&&) = default;
  ~sleep_source() { disarm(); }

  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base*) noexcept {
    done = done_fn;
    context = done_context;
    timer = lv_timer_create(&elapsed_cb, ms, this);
    if (timer == nullptr) return false;   // no memory for a timer: do not wait
    lv_timer_set_repeat_count(timer, 1);  // LVGL deletes the timer after it has run once
    return true;
  }

  void disarm() noexcept {
    if (timer != nullptr) lv_timer_delete(timer);
    timer = nullptr;
  }

  // For crui::first: what to do when the time runs out first.
  template <std::invocable F>
  handled<sleep_source, F> then(F handler) && {
    return {std::move(*this), std::move(handler)};
  }

  static void elapsed_cb(lv_timer_t* t) {
    auto* self = static_cast<sleep_source*>(lv_timer_get_user_data(t));
    self->timer = nullptr;  // LVGL deletes it when this callback returns
    self->done(self->context);
  }
};

// The next change of a state.
template <class T, class O>
struct change_source {
  // A watcher of the state, with the wait it belongs to.
  struct node : watch_node {
    change_source* owner = nullptr;
  };

  const state<T, O>* source = nullptr;
  void (*done)(void*) = nullptr;
  void* context = nullptr;
  node watcher{};
  bool armed = false;
  alignas(T) unsigned char before[sizeof(T)]{};  // the value when the wait began

  explicit change_source(const state<T, O>* s) : source(s) {}
  // Moved before it is armed only: the state's list points at an armed one.
  change_source(change_source&&) = default;
  ~change_source() { disarm(); }

  bool arm(void (*done_fn)(void*), void* done_context, task_promise_base*) noexcept {
    done = done_fn;
    context = done_context;
    watcher.owner = this;
    watcher.changed = &changed_cb;
    graph_access::watchers(*source).append(watcher);
    armed = true;
    const T now = source->get();
    std::memcpy(before, &now, sizeof(T));
    return true;
  }

  // The state takes the watcher out itself when it is reset or goes.
  void disarm() noexcept {
    watch_list::remove(watcher);
    armed = false;
  }

  // What the wait gives: the state's new value.
  T value() const noexcept { return source->get(); }

  // For crui::first: what to do when the state changes first. The handler may take
  // the new value.
  template <class F>
    requires std::invocable<F&, T> || std::invocable<F&>
  handled<change_source, F> then(F handler) && {
    return {std::move(*this), std::move(handler)};
  }

  static void changed_cb(watch_node& n) {
    auto* self = static_cast<node&>(n).owner;
    if (!self->armed) return;
    // A pointer is told on every set, even to the same address: that is no new value.
    const T now = self->source->get();
    if (std::memcmp(self->before, &now, sizeof(T)) == 0) return;
    self->disarm();
    self->done(self->context);
  }
};

// co_await of one source.
template <wait_source S>
struct wait {
  S source;
  std::coroutine_handle<> waiting{};
  task_promise_base* owner = nullptr;

  bool await_ready() const noexcept { return false; }

  template <task_promise_type P>
  bool await_suspend(std::coroutine_handle<P> h) {
    waiting = h;
    owner = &h.promise();
    if (cancel_pending(owner)) return true;  // the task is ending: just get suspended
    return source.arm(&done, this, owner);
  }

  // Two plain functions instead of one with a computed return type: GCC's analyzer
  // reports an uninitialized result for the latter when the type is void.
  auto await_resume() noexcept
    requires requires(S& s) { s.value(); }
  {
    return source.value();
  }
  void await_resume() noexcept
    requires(!requires(S& s) { s.value(); })
  {}

  static void done(void* context) {
    auto* self = static_cast<wait*>(context);
    resume_task(self->owner, self->waiting);
  }
};

template <wait_source S>
S& source_of(S& s) {
  return s;
}
template <class S, class F>
S& source_of(handled<S, F>& h) {
  return h.source;
}

// Calls the handler of an item that won, with the source's value if it takes one.
template <class S, class F>
decltype(auto) run(handled<S, F>& h) {
  if constexpr (requires { h.handler(h.source.value()); })
    return h.handler(h.source.value());
  else
    return h.handler();
}

template <class S, class F>
using result_of = decltype(run(std::declval<handled<S, F>&>()));

template <class... R>
struct common_result : std::common_type<R...> {};
template <class... R>
  requires(std::is_void_v<R> && ...)
struct common_result<R...> {
  using type = void;
};

// co_await crui::first(...): the first of several to be done. The others are cancelled.
//
//   int answer = co_await crui::first(ok.next().clicked.then([] { return 1; }),
//                                   cancel.next().clicked.then([] { return 2; }),
//                                   crui::sleep(5 * crui::sec).then([] { return 3; }));
//
// With handlers, the result is what the winner's handler returns. Without any,
// the result is the position of the winner, starting at 0.
template <class... Items>
struct first_of {
  static constexpr bool with_handlers = (is_handled<Items> && ...);
  static_assert(with_handlers || (!is_handled<Items> && ...),
                "crui: in crui::first, give a handler to every item (a.then([] { ... })) or to none.");

  static constexpr std::size_t none = static_cast<std::size_t>(-1);

  struct slot {
    first_of* self;
    std::size_t index;
  };

  std::tuple<Items...> items;
  std::array<slot, sizeof...(Items)> slots{};
  std::coroutine_handle<> waiting{};
  task_promise_base* owner = nullptr;
  std::size_t winner = none;
  bool arming = false;  // while the sources are armed: one that fires then wins, and the task goes on after

  explicit first_of(Items... i) : items(std::move(i)...) {}

  bool await_ready() const noexcept { return false; }

  template <task_promise_type P>
  bool await_suspend(std::coroutine_handle<P> h) {
    waiting = h;
    owner = &h.promise();
    arming = true;
    template for (constexpr auto i : indices<sizeof...(Items)>) {
      // Stop arming as soon as one is done already, or the task is ending.
      if (winner == none && !cancel_pending(owner)) {
        slots[i] = {this, i};
        // Arming one source may fire another: an animation that takes no time sets its state,
        // and a wait for that state's change is over. The one that fired first is the winner.
        if (!source_of(std::get<i>(items)).arm(&done, &slots[i], owner) && winner == none) winner = i;
      }
    }
    arming = false;
    if (cancel_pending(owner)) return true;  // just get suspended
    if (winner == none) return true;
    disarm_others();
    after_sources().drain();
    return cancel_pending(owner);  // true: just get suspended
  }

  auto await_resume() noexcept {
    if constexpr (with_handlers) {
      using result = typename common_result<decltype(run(std::declval<Items&>()))...>::type;
      template for (constexpr auto i : indices<sizeof...(Items)>) {
        if (winner == i) return static_cast<result>(run(std::get<i>(items)));
      }
      std::unreachable();
    } else {
      return winner;
    }
  }

  static void done(void* context) {
    const auto* s = static_cast<slot*>(context);
    first_of* self = s->self;
    if (self->winner != none) return;
    self->winner = s->index;
    if (self->arming) return;  // await_suspend goes on from here: the task is not resumed inside it
    self->disarm_others();
    resume_task(self->owner, self->waiting);
  }

 private:
  void disarm_others() noexcept {
    template for (constexpr auto i : indices<sizeof...(Items)>) {
      if (winner != i) source_of(std::get<i>(items)).disarm();
    }
  }
};

// A named event of a widget, as something to wait for.
template <lv_event_code_t Code>
event_source<Code> as_source(event_ref<Code> e) noexcept {
  return event_source<Code>{e.widget};
}
template <wait_source S>
S as_source(S s) noexcept {
  return s;
}
template <class S, class F>
handled<S, F> as_source(handled<S, F> h) noexcept {
  return h;
}

template <class T>
concept awaitable_item = requires(T t) { as_source(std::move(t)); };

template <wait_source S>
wait<S> operator co_await(S source) noexcept {
  return {std::move(source)};
}

}  // namespace detail

// co_await button.next().clicked
template <lv_event_code_t Code>
detail::wait<detail::event_source<Code>> operator co_await(event_ref<Code> e) noexcept {
  return {detail::event_source<Code>{e.widget}};
}

template <lv_event_code_t Code>
template <std::invocable F>
auto event_ref<Code>::then(F handler) const {
  return detail::handled<detail::event_source<Code>, F>{detail::event_source<Code>{widget},
                                                        std::move(handler)};
}

// co_await crui::sleep(300 * crui::ms)
inline detail::sleep_source sleep(duration time) noexcept { return detail::sleep_source{time.ms}; }

// T now = co_await crui::changed(speed): the value after the state's next change.
// The state must outlive the wait. A reset of the state ends no wait: the task then
// waits until it is ended, for example by deleting its owner.
template <class T, class O>
detail::change_source<T, O> changed(const state<T, O>& source) noexcept {
  return detail::change_source<T, O>{&source};
}

// co_await crui::first(a, b, c): whichever is done first. See detail::first_of.
template <detail::awaitable_item... Items>
auto first(Items... items) noexcept {
  return detail::first_of<decltype(detail::as_source(std::move(items)))...>{
      detail::as_source(std::move(items))...};
}

}  // namespace crui
