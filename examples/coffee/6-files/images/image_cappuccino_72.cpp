// The only file that decodes the photo "cappuccino-72": the drinks and the cup name it with crui::image_of.

#include <crui/image.hpp>

namespace {

constexpr unsigned char cappuccino_png[] = {
#embed "../../assets/cappuccino-72.png"
};

}  // namespace

template <>
const crui::decoded_image crui::image_object<"cappuccino-72"> = *crui::image_file<cappuccino_png>;
