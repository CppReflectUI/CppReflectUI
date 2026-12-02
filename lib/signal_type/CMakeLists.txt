# cppreflectui::signal_type: Signal's eight fonts, each drawn once in a file of its own (crui/signal_fonts.hpp).
# A program that links it and includes crui/signal_fonts.hpp pays no compile time for the fonts, and the
# linker takes only the fonts that it names. Off by default: CPPREFLECTUI_SIGNAL_TYPE.
file(GLOB signal_type_fonts CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/font_text_*.cpp)
add_library(cppreflectui_signal_type STATIC ${signal_type_fonts})
add_library(cppreflectui::signal_type ALIAS cppreflectui_signal_type)
target_link_libraries(cppreflectui_signal_type PUBLIC cppreflectui::cppreflectui PRIVATE cppreflectui_warnings)
# The font files lie in include/crui/signal/fonts, next to the headers that embed them.
target_compile_options(cppreflectui_signal_type PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/include/crui/signal)
# The fonts that it draws, for the build's check that every font a program names has a file
# (cmake/check_fonts.cmake): a program that links the library does not define them itself.
set_target_properties(cppreflectui_signal_type PROPERTIES CPPREFLECTUI_FONTS
  "text.numeral-2xl@crui::signal::type_design;text.numeral-xl@crui::signal::type_design;text.numeral-l@crui::signal::type_design;text.numeral-m@crui::signal::type_design;text.title@crui::signal::type_design;text.label@crui::signal::type_design;text.body@crui::signal::type_design;text.caption@crui::signal::type_design")
