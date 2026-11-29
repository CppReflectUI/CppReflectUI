// The only file that decodes the photo "cappuccino-72": the drinks and the cup name it with lv::image_of.

#include <lv/image.hpp>

namespace {

constexpr unsigned char cappuccino_png[] = {
#embed "../../assets/cappuccino-72.png"
};

}  // namespace

template <>
const lv::decoded_image lv::image_object<"cappuccino-72"> = *lv::image_file<cappuccino_png>;
