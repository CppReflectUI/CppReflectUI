// Settings that outlive the program: a struct of states, read from a store at the start and written after they
// changed. The store here is a text file; on a device it is a part of the flash.
//
//   ./example_keep settings.txt        sets the volume and the mode, as a user would
//   ./example_keep settings.txt again  a second run: both are as they were left

#include <crui/crui.hpp>
#include <crui/keep.hpp>

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <utility>

using namespace crui::units;

namespace {

//! [settings]
enum class mode { day, dark };

struct settings {
  crui::state_between<crui::counter, 0, 100> volume{crui::counter{40}};  // in percent
  crui::state<bool> muted{false};
  crui::state<mode> colours{mode::day};
};
constinit settings kept;
//! [settings]

//! [store]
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
//! [store]

//! [tree]
constexpr auto ui = crui::column(
  crui::slider({.ext_click_area = 20, .value = crui::bind(kept.volume)}),
  crui::label({.hidden = crui::bind(kept.muted), .text = crui::bind(kept.volume, "{} %")}),
  crui::button(
    {.size = {96 * px, 48 * px}, .on_clicked = [] { kept.muted = !kept.muted.get(); }},
    crui::label({.align = "center", .text = "Mute"})
  )
);
//! [tree]

constinit crui::frame<240, 160> frame;

bool as_left() {
  return kept.volume.get() == crui::counter{65} && kept.muted.get() &&
         kept.colours.get() == mode::dark;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 1;
  //! [keeper]
  crui::application app;
  text_file store{argv[1]};
  crui::keeper keeps{store, kept};  // the settings are read here, before anything shows them

  crui::display display{app, frame};
  const auto shown = crui::mount<ui>(display.screen());
  //! [keeper]
  if (!shown) return 2;
  if (argc > 2) return as_left() ? 0 : 3;

  kept.volume  = crui::counter{65};
  kept.muted   = true;
  kept.colours = mode::dark;
  //! [save]
  // This program ends now, so it does not wait until the settings have rested.
  return keeps.save() ? 0 : 4;
  //! [save]
}
