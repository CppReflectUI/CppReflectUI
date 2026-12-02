// The only file that decodes the photo "espresso-72": the drinks and the cup name it with crui::image_of.

#include <crui/image.hpp>

namespace {

constexpr unsigned char espresso_png[] = {
#embed "../../assets/espresso-72.png"
};

}  // namespace

template <>
const crui::decoded_image crui::image_object<"espresso-72"> = *crui::image_file<espresso_png>;
