// The only file that decodes the picture "sun".
//! [image]
#include <lv/image.hpp>

namespace {

constexpr unsigned char sun_png[] = {
#embed "sun.png"
};

}  // namespace

template <>
const lv::decoded_image lv::image_object<"sun"> = *lv::image_file<sun_png>;
//! [image]
