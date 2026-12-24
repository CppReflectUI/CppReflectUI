# Where a tree lives

`crui::mount` builds the widgets of a tree and returns a `crui::mounted` that owns them. The object also holds what the tree's nodes keep while the widgets exist. The compiler knows its size, so CppReflectUI allocates nothing for it: the object lives where the program puts it.

Header: `<crui/crui.hpp>`, the core; `<crui/shown.hpp>` for pages that follow a state; `<crui/one_of.hpp>` for a slot.

A `crui::mounted` is never copied or moved. LVGL's handler on the root widget points at it, and so may what the nodes keep. It is built in the variable that receives it, and it carries its own failure.

## In a variable

<!-- snippet: examples/mounting/main.cpp local -->
```cpp
  auto shown = crui::mount<toast>(display.screen());  // built in this variable; it never moves
  if (!shown.has_value()) return shown.error() == crui::mount_error::out_of_memory ? 2 : 3;
  shown->get<"message">().set({.text = "Saved at 12:00"});
```

`if (!shown)`, or `shown.has_value()`, tells whether LVGL had memory for the widgets, and `shown.error()` says why it had not. `shown->get<"id">()` reaches a widget by its id, as with `std::expected`. When the variable goes, the widgets go with it.

`set({...})` changes properties of a widget at run time, written in place as in a tree. A style in it is a named style, a look, or a style made with `crui::style({...})`: `set` holds a style by reference so that its argument stays small on the stack, and a style written out inline (`.style = {.radius = ...}`) is a compile error that says so. A prepared set of properties is a function that calls `set`, not a variable: a variable given to `set` is a compile error. A `set` calls the setters in the same order as a tree does, so what a tree sets in one order, a `set` sets in that order too.

What a `set` costs in stack on a Cortex-M4: <!-- number: set_stack.bytes -->2,600<!-- /number --> bytes for plain properties (`set({.value = 60})`, the nightly probe of <!-- number: set_stack.date -->2026-11-30<!-- /number -->), the same with a named style or a look, since the call holds a reference to it, and more with a style written inline as `crui::style({...})`, which is built in the call (not measured since a handler became one pointer, 24994e3c). The budget of 4 KB that every pull request and every night check covers the first two. On a small stack, name the style or use a look.

A mount is also refused with `crui::mount_error::out_of_memory` when LVGL's heap has less room in one piece than the longest list of styles a widget can have: 1008 bytes on a 64-bit target, 504 on a 32-bit one. LVGL v9.6.1 and the v10 pin grow a widget's list of styles without checking the allocation (lvgl/lvgl#11014), so CppReflectUI makes sure, before each style it adds, that the list could grow to its longest. A version of LVGL with the fix of lvgl/lvgl#11015 reports the failure itself; CppReflectUI then uses LVGL's answer and checks nothing beforehand.

A function may return `crui::mount<ui>(parent)`, and a struct may hold one as a member initialised from it: the result is built in place. A named `crui::mounted` cannot be returned, and a `std::vector` cannot hold one.

## In a global

A global made with `constinit` holds no widgets until `mount(parent)` runs. Before that, `home_page.has_value()` is false and `home_page.error()` is `crui::mount_error::not_mounted`. Its memory is the global itself, sized by the compiler: one mention of the tree, and nothing on the heap.

<!-- snippet: examples/mounting/main.cpp global -->
```cpp
constinit crui::mounted<home> home_page;  // no widgets yet: mounted once the display exists
constinit crui::mounted<dialog> asked;    // a window that opens and closes
```

<!-- snippet: examples/mounting/main.cpp mount-global -->
```cpp
  if (!home_page.mount(display.screen())) return 1;
  home_page->get<"title">().set({.text = "Ready"});
```

`mount(parent)` returns a `std::expected<void, crui::mount_error>`. When `crui::application` ends, LVGL deletes the widgets, and the global lets go of them.

## A window that opens and closes

`unmount()` deletes the widgets and ends what the nodes keep. The global is then not mounted, as before its first `mount(parent)`, and can be mounted again in the same memory. CppReflectUI allocates nothing for that: after a second mount, LVGL's heap is what it was after the first.

<!-- snippet: examples/mounting/main.cpp window -->
```cpp
  if (!asked.mount(display.screen())) return 4;  // the window opens
  app.advance(50 * ms), app.step();
  asked.unmount();                               // it closes: its widgets go
  if (!asked.mount(display.screen())) return 5;  // and opens again, in the same memory
```

`mount(parent)` works whenever the global is not mounted: never mounted, after `unmount()`, after a failed mount, and after the parent deleted the widgets. Mounting a global that is mounted breaks a precondition, and so does `unmount()` of one that is not.

`unmount()` is for the life of a root: a window that closes, a screen that is torn down. Pages that take turns inside a tree are switched with `crui::shown`, below.

## Pages that follow a state

Pages inside a tree follow a state: the tree shows the page of the state's value. `crui::shown` is in its own header, `#include <crui/shown.hpp>`.

<!-- snippet: examples/pages/main.cpp state -->
```cpp
enum class page { home, settings, about };
constinit crui::state<page> current{page::home};
constinit crui::state<bool> offline{false};
```

<!-- snippet: examples/pages/main.cpp tree -->
```cpp
// The buttons that choose the page.
constexpr auto menu = crui::column(
  {.size = {80 * px, 240 * px}},
  crui::button(
    {.size = {80 * px, 48 * px}, .on_clicked = [] { current = page::home; }},
    crui::label({.align = "center", .text = "Home"})
  ),
  crui::button(
    {.size = {80 * px, 48 * px}, .on_clicked = [] { current = page::settings; }},
    crui::label({.align = "center", .text = "Settings"})
  ),
  crui::button(
    {.size = {80 * px, 48 * px}, .on_clicked = [] { current = page::about; }},
    crui::label({.align = "center", .text = "About"})
  )
);

// The page that follows `current`, and a banner above it while the device is offline.
constexpr auto pages = crui::shown(
  current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
  crui::is<page::home>(home, {.on_shown = &greet, .on_front = &count_visit}),
  crui::is<page::settings>(settings), crui::is<page::about>(about)
);

constexpr auto content = crui::column(
  {.size = {240 * px, 240 * px}},
  crui::group({.size = {240 * px, 30 * px}}, crui::when(offline, offline_banner)),
  crui::group({.size = {240 * px, 200 * px}}, pages)
);

constexpr auto ui = crui::row({.size = {320 * px, 240 * px}}, menu, content);
```

- `crui::shown(current, arms...)` shows the tree of the current value of a state of an enum or a bool. A page that is not shown has no widgets.
- `crui::when(offline, offline_banner)` shows a tree while a flag is true, and nothing while it is false.
- Every value has one arm, and the compiler checks it. The arms are the patterns of [crui::match](match.md), and `crui::otherwise()` takes the values left.
- With `{.enter = slide_in, .leave = slide_out}` the pages slide, through `crui::transition`. The new page is built before the old one leaves. On a display with room for pictures they slide as pictures of themselves: [Slide pages as pictures](application.md#slide-pages-as-pictures).
- A change to a value that comes before the one shown, in the order the enum declares them, goes back: `.enter_back` and `.leave_back` slide the new page in from the left and the old one out to the right. Left out, they are `.enter` and `.leave`. The direction is the order of the enumerators, whatever the distance, so `current = page::home;` from any later page slides back.
- A page that moves in its own way takes `.enter` and `.leave` in its arm, `crui::is<page::about>(about, {.enter = from_top, .leave = to_top})`: they beat the ones of `crui::shown` whatever the direction, and the pages beside it keep theirs. `.enter_back` and `.leave_back` of an arm are for a page that comes in another way when the change goes back; left out they are the arm's `.enter` and `.leave`.
- `.on_shown` runs each time a page is built. `.on_front` runs each time it comes to the front.
- A switch waits for the start of the display's next refresh, and CppReflectUI allocates nothing for it. `crui::settle()` switches at once.

Screens that lie over each other, with a way back from each, are a `crui::navigator`: [Screens with a way back](navigation.md).

A page of another file is declared where the tree is, `extern const crui::page home_page;`. Its own file defines it: `constinit const crui::page home_page = crui::page_of<ui>;`.

Nobody writes a size. The pages of other files take one block of LVGL's heap at mount: two slots of the largest page. The [printer walkthrough](port-slint-printer.md) keeps each page in a file of its own.

## A window that shows one of several trees

`crui::one_of<saving, failed>` is one slot for one of several trees, as `std::variant` holds one of several types. It is in its own header: a program that uses a slot writes `#include <crui/one_of.hpp>`, so that other files do not pay for it. Its size and alignment are those of the largest `crui::mounted` of its trees, and one tree is alive at a time.

<!-- snippet: examples/mounting/main.cpp slot -->
```cpp
constinit crui::one_of<saving, failed> status;  // a window that shows one of two dialogs
```

`status.mount<failed>(parent)` ends the tree that is there first, then builds `failed` in the same memory. CppReflectUI allocates nothing for it, so switching many times ends at the heap it started from. A failed mount leaves the slot empty, with its error. A tree that is not one of the slot's is a compile error that lists them.

<!-- snippet: examples/mounting/main.cpp slot-use -->
```cpp
  if (!status.mount<saving>(display.screen())) return 6;
  app.advance(50 * ms), app.step();
  if (!status.mount<failed>(display.screen())) return 7;  // saving ends first, in the same memory
  status.visit(
    [](crui::held<failed> f) { f->get<"reason">().set({.text = "The card is full"}); },
    [](const auto&) {}
  );  // saving has nothing to update
```

The slot carries its failure as `crui::mounted` does: `if (!status)`, `status.has_value()`, and `status.error()`, which is `crui::mount_error::not_mounted` while it holds no tree. `status.holds<failed>()` tells which tree is mounted. `unmount()` deletes the widgets, and so does the parent or C code: the slot is empty afterwards.

`visit` takes any number of functions, and the parameter type of each is its pattern. `crui::held<failed>` takes that tree, `auto` every tree that no other arm names, and `crui::not_mounted` the empty slot. Without an arm for the empty slot, arms that return nothing are skipped there, and arms that return `R` give `std::optional<R>`; with it, the result is `R`. A tree that no arm takes, or an arm that can never be called, is a compile error that lists the slot's trees.

The result is the common type of what the arms return, as `std::visit` allows: an arm that returns `int` and one that returns `double` give `double`. `status.visit<R>(arms...)` names it instead, as `std::visit<R>` does: every arm's result converts to `R`, such as `std::variant<int, std::string_view>`, and `visit<void>` discards them. An arm whose result does not convert is a compile error that names its type and `R`.

### A handle, not a reference

An arm gets a `crui::held<failed>`, a small value that never owns: the slot, with the tree in its type. Every use checks that the slot holds that tree at that moment. `f->get<"reason">()` and `*f` break a precondition once the slot was unmounted or holds another tree. `if (f)` and `f.has_value()` ask without breaking one. So an arm may mount another tree into the same slot: its handle then no longer holds, and a use after that is caught, not a dead reference. `status.get<failed>()` gives the same handle outside a visit.

A handle may be copied and kept. It holds again when the same tree is mounted again: it answers "does the slot hold `failed` now?", not "is this the mount I saw?". A handle must not outlive its slot: a slot is a `constinit` global, or it outlives its handles. Writing `crui::mounted<failed>&` in an arm is a compile error that says to write `crui::held<failed>`.

A slot is for a root, as `unmount()` is: a window that shows one of several dialogs. Pages that take turns inside a tree are switched with `crui::shown` (above).

## In memory that is not a variable

`crui::mount_in` builds a `crui::mounted` in memory that is not a variable of its own, such as a slice of one region reserved at start. `crui::storage_size<ui>` and `alignof(crui::mounted<ui>)` say how much it needs, and `std::destroy_at` ends it.

```cpp
std::span<std::byte> slice = region.subspan(offset, crui::storage_size<dialog>);  // reserved at start
auto& in_region = crui::mount_in<dialog>(slice, display.screen());
```

## When the parent goes first

The parent may delete the widgets first: its own `crui::mounted`, or C code through `raw()`. The `crui::mounted` notices, through one handler on the root widget. It lets go of what the nodes keep and is not mounted any more: `!root`, and `root()` is empty. Deleting a single widget of a mounted tree through the C API is not supported: a widget of a tree goes with its tree.

This holds while the tree is still being mounted too. A handler of the program can run then: a text area that passes its events on tells a handler above it of its first text. When that handler deletes the tree or a widget above it, `mount(parent)` returns `crui::mount_error::not_mounted`, nothing of the tree is touched afterwards, and the object can be mounted again. Such a handler does not call `unmount()` on the tree that is being mounted: that breaks a precondition.

## Giving the widgets away

`detach()` and `crui::place` leave the widgets to their parent, as the C API does. They work for a tree whose nodes keep nothing at run time. For a tree that keeps something, both are compile errors that say so: keep its `crui::mounted` as long as the widgets are shown.
