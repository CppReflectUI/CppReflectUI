// The only file that decodes the picture "sky".
//! [image]
#include <crui/image.hpp>

namespace {

constexpr unsigned char sky_png[] = {
#embed "sky.png"
};

}  // namespace

template <>
const crui::decoded_image crui::image_object<"sky"> = *crui::image_file<sky_png>;
//! [image]
