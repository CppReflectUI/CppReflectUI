# The program links CppReflectUI through a library of its own, made before CppReflectUI is added.
add_library(ui INTERFACE)
target_link_libraries(ui INTERFACE cppreflectui::cppreflectui)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE ui)
