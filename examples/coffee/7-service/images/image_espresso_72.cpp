// The only file that decodes the photo "espresso-72": the drinks and the cup name it with lv::image_of.

#include <lv/image.hpp>

namespace {

constexpr unsigned char espresso_png[] = {
#embed "../../assets/espresso-72.png"
};

}  // namespace

template <>
const lv::decoded_image lv::image_object<"espresso-72"> = *lv::image_file<espresso_png>;
