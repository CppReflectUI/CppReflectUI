// The only file that decodes the photo "latte-72": the drinks and the cup name it with lv::image_of.

#include <lv/image.hpp>

namespace {

constexpr unsigned char latte_png[] = {
#embed "../../assets/latte-72.png"
};

}  // namespace

template <>
const lv::decoded_image lv::image_object<"latte-72"> = *lv::image_file<latte_png>;
