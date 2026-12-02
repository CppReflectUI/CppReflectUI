// A home screen with four tiles, and the lines of a job: the compiler writes both.
// docs/repetition.md walks through this file.
// editor-check: skip, it has annotations ([[=crui::caption{...}]]), which Clang does not read yet

#include <crui/list.hpp>
#include <crui/crui.hpp>
#include <crui/repeat.hpp>

using namespace crui::units;

namespace {

//! [tiles]
enum class page { none, print, scan, copy, usb };
constinit crui::state<page> shown{page::none};

// The label of a tile is a member of `labels` with the name of the enumerator.
struct labels {
  static constexpr char print[] = "Print";
  static constexpr char scan[]  = "Scan";
  static constexpr char copy[]  = "Copy";
  static constexpr char usb[]   = "USB";
};

constexpr auto tile = []<page Page> {
  return crui::button(
    {.size = {80 * px, 60 * px}, .on_clicked = [] { shown = Page; }},
    crui::label({.text = crui::like<Page, labels>})
  );
};

constexpr auto home = crui::row(
  {.size = {100 * pct, crui::size_content}}, crui::for_each<page, crui::but<page::none>>(tile)
);
//! [tiles]

//! [lines]
struct job_id {
  int value;
};

struct job {
  job_id id;
  const char* title;
  [[= crui::caption{"Owner"}]] const char* owner;
  [[= crui::caption{"Pages"}]] crui::counter pages;
  [[= crui::caption{"Size"}]] const char* size;
};

constexpr auto line = []<crui::field F> {
  return crui::row(crui::label({.text = F.caption}), crui::label({.text = F.text()}));
};

constinit crui::list<job, 4> queue;
constexpr auto details = crui::column(
  {.size = {100 * pct, crui::size_content}},
  crui::each(queue, &job::id, crui::column(crui::for_each_field<job>(line)))
);
//! [lines]

//! [tubes]
struct tube {
  int percent;
};
constexpr tube levels[] = {{90}, {50}, {80}, {10}};

constexpr auto gauges =
  crui::row({.size = {100 * pct, crui::size_content}}, crui::for_each<levels>([]<tube T> {
              return crui::bar({
                .range = {0, 100},
                .size  = {20 * px, 80 * px},
                .value = {T.percent, false},
              });
            }));
//! [tubes]

constexpr auto screen = crui::column({.size = {100 * pct, 100 * pct}}, home, details, gauges);

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<screen>(display.screen());
  if (!root) return 1;
  if (!queue.push_back({{1}, "Report.pdf", "info@example.com", crui::counter{6}, "143 kB"}))
    return 2;
  app.step();
  return 0;
}
