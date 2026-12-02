// The only file that decodes the photo "lungo-72": the drinks and the cup name it with crui::image_of.

#include <crui/image.hpp>

namespace {

constexpr unsigned char lungo_png[] = {
#embed "../../assets/lungo-72.png"
};

}  // namespace

template <>
const crui::decoded_image crui::image_object<"lungo-72"> = *crui::image_file<lungo_png>;
