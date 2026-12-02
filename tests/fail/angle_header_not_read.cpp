#include <crui/crui.hpp>
// A setter with an angle, declared where CppReflectUI has not read the doc comments.
void lv_dial_set_rotation(lv_obj_t* dial, int32_t rotation);
constexpr auto type = crui::detail::angle_type_of(^^lv_dial_set_rotation);
