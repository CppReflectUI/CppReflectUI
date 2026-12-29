# The pages of examples/watch, unchanged, and a main for this board.
set(watch ${CMAKE_CURRENT_LIST_DIR}/../../../../examples/watch)
file(GLOB pages ${watch}/shell.cpp ${watch}/tiles.cpp ${watch}/messages.cpp ${watch}/wifi.cpp ${watch}/calendar.cpp ${watch}/route.cpp ${watch}/guidance.cpp ${watch}/guidance_words.cpp ${watch}/screens/*.cpp ${watch}/design/font_*.cpp)
idf_component_register(SRCS main.cpp forecast.cpp ical.cpp follow_calendar.cpp follow_weather.cpp follow_wifi.cpp png_rows.cpp png_inflate.cpp follow_map.cpp tile_store.cpp route_answer.cpp follow_route.cpp follow_music.cpp drawable.cpp ${pages} INCLUDE_DIRS ${watch}
                       PRIV_REQUIRES board esp_rom LDFRAGMENTS linker.lf)
# -DWATCH_SCENARIOS=ON builds the test image in place of the watch: the scenarios of examples/watch/scenarios,
# each run on a line of the console (scenarios_main.cpp in place of main.cpp). One that needs what the image
# leaves out says why it stays on the desk.
option(WATCH_SCENARIOS "Build the image that runs the watch's scenarios" OFF)
if(WATCH_SCENARIOS)
  set(journeys ${watch}/scenarios)
  get_target_property(sources ${COMPONENT_LIB} SOURCES)
  list(FILTER sources EXCLUDE REGEX "/main/main\\.cpp$")
  set_target_properties(${COMPONENT_LIB} PROPERTIES SOURCES "${sources}")
  file(GLOB scenario_files ${journeys}/*.cpp)
  list(FILTER scenario_files EXCLUDE REGEX "/scenarios/main\\.cpp$")  # the host's runner
  # The sample calendar is no source of the watch: only the scenarios start with it.
  target_sources(${COMPONENT_LIB} PRIVATE scenarios_main.cpp hardware_checks.cpp ${scenario_files} ${journeys}/../sample_calendar.cpp)
endif()
# The settings of the watch: the facts of this chip.
cppreflectui_settings(${COMPONENT_LIB} ../cppreflectui.json)
# The build fails for an allocation that known_allocations.txt does not list (cmake/check_allocations.cmake).
if(NOT WATCH_SCENARIOS)  # a scenario may allocate: it is no part of the watch
  cppreflectui_allocation_sites(${COMPONENT_LIB} KNOWN known_allocations.txt)
endif()
