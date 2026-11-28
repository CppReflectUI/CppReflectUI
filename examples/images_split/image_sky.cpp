// The only file that decodes the picture "sky".
//! [image]
#include <lv/image.hpp>

namespace {

constexpr unsigned char sky_png[] = {
#embed "sky.png"
};

}  // namespace

template <>
const lv::decoded_image lv::image_object<"sky"> = *lv::image_file<sky_png>;
//! [image]
