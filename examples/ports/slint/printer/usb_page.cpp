// The USB page: a photo from a stick, which file, how many copies, color or not, and print.
// The photos are cropped to fit; their credits are in NOTICE.md.

#include <crui/encoded_image.hpp>

#include "fonts.hpp"
#include "pages.hpp"
#include "parts.hpp"
#include "job_options.hpp"
#include "queue.hpp"

#include <array>

namespace printer {
namespace {

constexpr unsigned char cat_jpg[] = {
#embed "photos/cat.jpg"
};
constexpr unsigned char dog_jpg[] = {
#embed "photos/dog.jpg"
};
constexpr unsigned char elephant_jpg[] = {
#embed "photos/elephant.jpg"
};
constexpr unsigned char snake_jpg[] = {
#embed "photos/snake.jpg"
};

constexpr std::array photos{
  crui::encoded_image<cat_jpg>,
  crui::encoded_image<dog_jpg>,
  crui::encoded_image<elephant_jpg>,
  crui::encoded_image<snake_jpg>
};
constexpr const char* names[] = {"cat.jpg", "dog.jpg", "elephant.jpg", "snake.jpg"};

constexpr int column        = page_width / 2;
constexpr int photo_width   = column - 2 * 20;
constexpr int photo_height  = window_height - header_height - 2 * 20;
constexpr int side          = 20;
constexpr int control_width = column - 2 * side;

using options = job_options<job_kind::usb>;
crui::weak<crui::view<"dropdown">> file_choice;

void start() {
  if (file_choice) start_job(names[file_choice.get().get<"selected">()]);
}

constexpr auto title_font = type(tok.text.title);
constexpr auto label_font = type(tok.text.label);
constexpr auto body_font  = type(tok.text.body);

constexpr int y_file   = header_height + side;
constexpr int y_copies = y_file + choice_height + side;
constexpr int y_color  = y_copies + control_height + side;
constexpr int y_start  = y_color + 22 + 4 + 50 + side;

constexpr auto ui = crui::group(
  {
    .size  = {100 * pct, 100 * pct},
    .style = {.bg_color = tok.window.background, .bg_opa = tok.solid},
  },
  back_header("USB", "Choose Settings", title_font, body_font),
  crui::image({
    .id    = "photo",
    .size  = {photo_width * px, photo_height * px},
    .src   = photos[0],
    .x     = side * px,
    .y     = y_file * px,
    .style = {.radius = tok.window.radius},
  }),
  crui::group(
    {.size = {control_width * px, choice_height * px}, .x = (column + side) * px, .y = y_file * px},
    choice(
      "Select File:", "cat.jpg\ndog.jpg\nelephant.jpg\nsnake.jpg", label_font, control_width, "file"
    )
  ),
  crui::group(
    {.size = {item_width * px, control_height * px}, .x = (column + side) * px, .y = y_copies * px},
    spin_box("Copies", options::count, &options::fewer, &options::more, body_font)
  ),
  crui::label({
    .text  = "Color",
    .x     = (column + side) * px,
    .y     = y_color * px,
    .style = {.text_color = tok.label.primary, .text_font = label_font},
  }),
  crui::group(
    {.x = (column + side) * px, .y = (y_color + 26) * px},
    color_button(options::color_label, control_width, 50, &options::toggle_color, body_font)
  ),
  crui::group(
    {.x = (column + side) * px, .y = (y_start + 26) * px},
    wide_button(
      "Start printing", control_width, 60, &start, tok.button.primary, tok.button.primary,
      label_font
    )
  )
);

// The photo follows the file that is chosen.
crui::task<> show_chosen(crui::view<"image"> photo, crui::view<"dropdown"> file) {
  for (;;) {
    co_await file.next().value_changed;
    photo.set<"src">(photos[file.get<"selected">()]);
  }
}

// Each time the page is shown: the dropdown that Start printing reads, and the photo that follows it.
void start_usb(crui::held<ui> page) {
  file_choice = crui::weak<crui::view<"dropdown">>{page->get<"file">()};
  crui::spawn(show_chosen(page->get<"photo">(), page->get<"file">()), page->root());
}

}  // namespace

constinit const crui::page usb_page = crui::page_of<ui, {.on_shown = &start_usb}>;

}  // namespace printer
