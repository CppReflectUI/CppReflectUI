# Settings that outlive a restart

What the user has set comes back when the device starts again: `crui::keeper` reads a struct of states from a store at the start, and writes each one a while after it changed.

Header: `<crui/keep.hpp>`.

## The settings

<!-- snippet: examples/keep/main.cpp settings -->
```cpp
enum class mode { day, dark };

struct settings {
  crui::state_between<crui::counter, 0, 100> volume{crui::counter{40}};  // in percent
  crui::state<bool> muted{false};
  crui::state<mode> colours{mode::day};
};
constinit settings kept;
```

Every member is kept, and the member's name is its key in the store. So there is no list beside the struct in which a new setting can be forgotten. A state that starts anew each time, such as a stopwatch that runs, stays outside the struct.

The members are ordinary states: a widget follows them, a handler assigns them, and a `crui::computed` reads them.

<!-- snippet: examples/keep/main.cpp tree -->
```cpp
constexpr auto ui = crui::column(
  crui::slider({.ext_click_area = 20, .value = crui::bind(kept.volume)}),
  crui::label({.hidden = crui::bind(kept.muted), .text = crui::bind(kept.volume, "{} %")}),
  crui::button(
    {.size = {96 * px, 48 * px}, .on_clicked = [] { kept.muted = !kept.muted.get(); }},
    crui::label({.align = "center", .text = "Mute"})
  )
);
```

| Member | What it may hold |
|---|---|
| `crui::state_between<T, Least, Most>` | A number: a `crui::counter`, a named number or a quantity, from `Least` to `Most` |
| `crui::state<bool>` | A bool |
| `crui::state<E>` | An enumerator of the enum `E` |

A text, a colour and a length are not kept: keep the number, the bool or the enum they are made from.

## The store

The library knows no flash and no file. A store is any object with these two functions:

<!-- snippet: examples/keep/main.cpp store -->
```cpp
// Each write adds a line, so the last line of a key is the one that holds.
class text_file {
  std::string path_;

 public:
  explicit text_file(std::string path) : path_{std::move(path)} {}

  std::optional<std::int32_t> read(const char* key) {
    std::ifstream lines{path_};
    std::optional<std::int32_t> found;
    std::string name;
    for (std::int32_t number = 0; lines >> name >> number;)
      if (name == key) found = number;
    return found;
  }

  bool write(const char* key, std::int32_t number) {
    std::ofstream lines{path_, std::ios::app};
    lines << key << ' ' << number << '\n';
    return static_cast<bool>(lines);
  }
};
```

`read` gives nothing for a key that was never written. `write` says whether the number is stored. A key has at most 15 characters, the most that the store of ESP-IDF takes. [The watch's store](https://github.com/CppReflectUI/CppReflectUI/blob/main/ports/esp32s3_amoled_175/board/flash.cpp) on an ESP32-S3 is this pair of functions over that store.

## The keeper

<!-- snippet: examples/keep/main.cpp keeper -->
```cpp
  crui::application app;
  text_file store{argv[1]};
  crui::keeper keeps{store, kept};  // the settings are read here, before anything shows them

  crui::display display{app, frame};
  const auto shown = crui::mount<ui>(display.screen());
```

Make it after the application and before the tree is mounted, so that the first frame shows the values that were kept.

- **Writing.** A change is written once nothing kept has changed for two seconds: a slider that is dragged is one write and not fifty. `crui::keeper keeps{store, kept, {.rest = 500 * ms}}` waits for another time. Only a value that differs from what the store has is written.
- **Losing power.** What changed within that time is lost. `keeps.save()` writes at once, for a program that knows that it ends, and the destructor of the keeper calls it.
- **A store that refuses.** `save()` is false, and the value is written after the next change.

<!-- snippet: examples/keep/main.cpp save -->
```cpp
  // This program ends now, so it does not wait until the settings have rested.
  return keeps.save() ? 0 : 4;
```

A value that never rests, such as a clock or an animation, is never written: keep none here.

## What is read is checked

A store is outside the program: it may be damaged, or written by an older version. A number outside its range, and a number that no enumerator has, is not taken, and the state keeps its default. That is why a number needs a range:

<!-- message: keep_no_range -->
```text
error: static assertion failed: crui::keeper: `volume` is a number with no range, so a wrong number in the store could not be told from a right one. Say what it may be: crui::state_between<crui::counter, 0, 100>.
```

An enum is kept by the numbers of its enumerators. Give them numbers of their own, `enum class mode { day = 1, dark = 2 }`, if their order may change in a later version. A member with a new name has a new key, so it starts from its default.

## What the compiler checks

- a number has no range (`keep_no_range`), its range is the wrong way round (`state_between_reversed`), or a bool has one (`state_between_bool`);
- the default of a number lies outside its range (`state_between_start`);
- a member is no state (`keep_no_state`), or holds a text, a colour or a length (`keep_text`);
- a name is too long for a key (`keep_long_name`), or the struct has no member (`keep_nothing`).

A program that sets a number outside its range at run time breaks a contract when the value is written.
