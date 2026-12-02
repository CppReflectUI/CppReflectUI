// The only file that decodes the photo "latte-72": the drinks and the cup name it with crui::image_of.

#include <crui/image.hpp>

namespace {

constexpr unsigned char latte_png[] = {
#embed "../../assets/latte-72.png"
};

}  // namespace

template <>
const crui::decoded_image crui::image_object<"latte-72"> = *crui::image_file<latte_png>;
