// The only file that decodes the picture "sun".
//! [image]
#include <crui/image.hpp>

namespace {

constexpr unsigned char sun_png[] = {
#embed "sun.png"
};

}  // namespace

template <>
const crui::decoded_image crui::image_object<"sun"> = *crui::image_file<sun_png>;
//! [image]
