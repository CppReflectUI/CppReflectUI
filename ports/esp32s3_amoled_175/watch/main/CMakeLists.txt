# The pages of examples/watch, unchanged, and a main for this board.
set(watch ${CMAKE_CURRENT_LIST_DIR}/../../../../examples/watch)
file(GLOB pages ${watch}/shell.cpp ${watch}/tiles.cpp ${watch}/messages.cpp ${watch}/wifi.cpp ${watch}/calendar.cpp ${watch}/route.cpp ${watch}/guidance.cpp ${watch}/guidance_words.cpp ${watch}/screens/*.cpp ${watch}/design/font_*.cpp)
idf_component_register(SRCS main.cpp forecast.cpp ical.cpp follow_calendar.cpp follow_weather.cpp follow_wifi.cpp png_rows.cpp png_inflate.cpp follow_map.cpp tile_store.cpp route_answer.cpp follow_route.cpp follow_music.cpp drawable.cpp ${pages} INCLUDE_DIRS ${watch}
                       PRIV_REQUIRES board esp_rom LDFRAGMENTS linker.lf)
# The settings of the watch: the facts of this chip.
cppreflectui_settings(${COMPONENT_LIB} ../cppreflectui.json)
# The build fails for an allocation that known_allocations.txt does not list (cmake/check_allocations.cmake).
cppreflectui_allocation_sites(${COMPONENT_LIB} KNOWN known_allocations.txt)
