// The only file that decodes the photo "lungo-72": the drinks and the cup name it with lv::image_of.

#include <lv/image.hpp>

namespace {

constexpr unsigned char lungo_png[] = {
#embed "../../assets/lungo-72.png"
};

}  // namespace

template <>
const lv::decoded_image lv::image_object<"lungo-72"> = *lv::image_file<lungo_png>;
