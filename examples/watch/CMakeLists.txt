# The watch of design/watch: a face, quick settings, a volume ring, a launcher and its fourteen applications on a round
# display, turned by a bezel. `watch` checks the screens and writes their pictures; the pages are one library, so the
# window does not compile them again.
set(pages shell.cpp messages.cpp screens/messages.cpp screens/face.cpp screens/quick_settings.cpp screens/volume.cpp
    screens/launcher.cpp screens/map.cpp tiles.cpp route.cpp guidance.cpp guidance_words.cpp
    screens/navigation.cpp screens/map_options.cpp screens/notification.cpp
    screens/media.cpp calendar.cpp sample_calendar.cpp screens/agenda.cpp
    screens/weather.cpp screens/timer.cpp screens/stopwatch.cpp screens/alarm.cpp screens/torch.cpp
    screens/breath.cpp screens/water.cpp screens/dice.cpp screens/sums.cpp screens/about.cpp
    wifi.cpp screens/wifi.cpp screens/wifi_password.cpp
    design/font_text_numeral_xl.cpp design/font_text_numeral_l.cpp design/font_text_numeral.cpp
    design/font_text_unit.cpp design/font_text_title.cpp design/font_text_label.cpp
    design/font_text_caption.cpp design/font_text_message.cpp design/font_icon_control.cpp design/font_icon_turn.cpp
    design/font_icon_mark.cpp design/font_icon_tile.cpp)
add_library(watch_pages OBJECT ${pages})
target_link_libraries(watch_pages PUBLIC cppreflectui::cppreflectui cppreflectui_warnings)
target_include_directories(watch_pages INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)  # <watch/state.hpp> for the tests
add_executable(watch main.cpp)
target_link_libraries(watch PRIVATE watch_pages)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/watch_out)
add_test(NAME example_watch COMMAND watch WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/watch_out)
# The watch as its wearer meets it: one test for each scenario of scenarios/, each in a process of its
# own, so that the tests can run side by side. Each leaves what its scenario said in
# scenario_runs/<name>.log, which CI makes into the report of the job.
add_executable(watch_scenarios scenarios/main.cpp scenarios/all.cpp scenarios/stage.cpp scenarios/face.cpp scenarios/launcher.cpp
               scenarios/launcher_finger.cpp scenarios/map.cpp scenarios/map_fingers.cpp scenarios/route.cpp
               scenarios/messages.cpp scenarios/buttons.cpp scenarios/motion.cpp
               scenarios/music.cpp scenarios/running.cpp scenarios/agenda.cpp scenarios/wifi.cpp scenarios/rest.cpp
               scenarios/settings.cpp scenarios/restart.cpp scenarios/calls.cpp)
target_link_libraries(watch_scenarios PRIVATE watch_pages)
# The features and journeys as data, a test of each scenario, their report and the manual's check.
# The scenarios of the kept settings run with a file of settings, in an order: they have tests of their own below.
# With WATCH_SCENARIO_SCREENCASTS each scenario also keeps its frames, and the report shows it as it moved.
# Off by default: the report then takes minutes to write.
option(WATCH_SCENARIO_SCREENCASTS "The report of the watch's scenarios shows each as a moving picture" OFF)
set(asked)
if(WATCH_SCENARIO_SCREENCASTS)
  list(APPEND asked SCREENCAST)
endif()
# The manual tells scenarios of this run and shows its screens. LVGL v10 may draw other pixels.
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
  list(APPEND asked MANUAL manual/README.md)
endif()
set(runs ${CMAKE_CURRENT_BINARY_DIR}/scenario_runs)
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  cppreflectui_scenario_tests(watch_scenario PROGRAM watch_scenarios DATA features.json EXCEPT "^settings_"
                              RUNS ${runs} OUT ${CMAKE_CURRENT_BINARY_DIR}/scenario_report TESTS scenarios ${asked})
endif()
if(Python3_FOUND AND scenarios)  # no test of a scenario before features.json is written
  file(MAKE_DIRECTORY ${runs}/at_a_device_frame)
  # The journeys a board runs, with the clock stepping as a board's frames do: a wait lasts a frame there,
  # 30 ms and more while the launcher is drawn. The flick is the one that fails with a finger that counts
  # its waits in place of the time.
  set(a_device_frame 30)
  foreach(scenario launcher_choice launcher_pull launcher_flick launcher_open_and_leave launcher_resting_finger
                   launcher_follows_finger launcher_finger_way launcher_tap launcher_memory
                   launcher_second_swipe)
    add_test(NAME watch_scenario_${scenario}_at_a_device_frame
             COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/scenario_report.py --check
                     --log ${runs}/at_a_device_frame/${scenario}.log --run $<TARGET_FILE:watch_scenarios>
                     --frame ${a_device_frame} ${scenario})
  endforeach()
  # A restart: two processes with one file of settings between them, the second after the first.
  set(settings ${runs}/settings.txt)
  add_test(NAME watch_settings_none COMMAND ${CMAKE_COMMAND} -E rm -f ${settings})
  set_tests_properties(watch_settings_none PROPERTIES FIXTURES_SETUP no_settings)
  foreach(scenario settings_set settings_kept)
    add_test(NAME watch_scenario_${scenario}
             COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/scenario_report.py --check
                     --log ${runs}/${scenario}.log
                     --run $<TARGET_FILE:watch_scenarios> --kept ${settings} ${scenario})
  endforeach()
  set_tests_properties(watch_scenario_settings_set PROPERTIES FIXTURES_REQUIRED no_settings FIXTURES_SETUP settings_set)
  set_tests_properties(watch_scenario_settings_kept PROPERTIES FIXTURES_REQUIRED settings_set)
  # The store of an earlier watch, which had a mute: muted, and then what the wearer chose after; and not muted.
  foreach(was muted loud)
    set(old ${runs}/settings_was_${was}.txt)
    add_test(NAME watch_settings_old_${was}
             COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/stored_${was}.txt ${old})
    set_tests_properties(watch_settings_old_${was} PROPERTIES FIXTURES_SETUP old_${was})
    add_test(NAME watch_scenario_settings_was_${was}
             COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/scenario_report.py --check
                     --log ${runs}/settings_was_${was}.log
                     --run $<TARGET_FILE:watch_scenarios> --kept ${old} settings_was_${was})
    set_tests_properties(watch_scenario_settings_was_${was} PROPERTIES FIXTURES_REQUIRED old_${was})
  endforeach()
  add_test(NAME watch_scenario_settings_mute_put_off
           COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/scenario_report.py --check
                   --log ${runs}/settings_mute_put_off.log
                   --run $<TARGET_FILE:watch_scenarios> --kept ${runs}/settings_was_muted.txt settings_was_loud)
  set_tests_properties(watch_scenario_settings_was_muted PROPERTIES FIXTURES_SETUP chose_again)
  set_tests_properties(watch_scenario_settings_mute_put_off PROPERTIES FIXTURES_REQUIRED "old_muted;chose_again")
endif()
# The list of sample texts that a board's build refuses is written from the sources: this fails for sample
# code that is not marked as such (sample_texts.cmake).
if(Python3_FOUND AND scenarios)  # no test of a scenario before features.json is written
  include(sample_texts.cmake)
  add_test(NAME watch_sample_texts
           COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/list_sample_texts.py
                   --out ${CMAKE_CURRENT_BINARY_DIR}/sample_texts.txt ${watch_sample_text_arguments})
endif()
# The pictures are the ones the mock-up is compared with. LVGL v10 may draw other pixels.
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
  set_tests_properties(example_watch PROPERTIES FIXTURES_SETUP watch_pictures)
  foreach(picture face face_unknown face_running quick_settings volume applications launcher_moving map map_dark map_menu navigation navigation_menu
                  map_options messages notification
                  media agenda agenda_yesterday agenda_none back pairing message weather timer stopwatch alarm torch breath
                  water dice sums about
                  wifi wifi_password wifi_letters wifi_refused wifi_long)
    string(REPLACE "_" "-" reference ${picture})
    add_test(NAME example_watch_${picture}_picture
             COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/watch_out/watch_${picture}.png
                     ${PROJECT_SOURCE_DIR}/docs/media/watch-${reference}.png)
    set_tests_properties(example_watch_${picture}_picture PROPERTIES FIXTURES_REQUIRED watch_pictures)
  endforeach()
endif()
if(CPPREFLECTUI_BUILD_WINDOW_EXAMPLES)  # the window needs SDL2
  add_executable(watch_window platform/window.cpp)
  target_link_libraries(watch_window PRIVATE watch_pages cppreflectui_sdl_window)
endif()

# The watch's typeface is a copy of the site's Barlow, beside the design that embeds it: every
# file of the folder must equal the site's file of the same name.
file(GLOB copied RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/design/fonts ${CMAKE_CURRENT_SOURCE_DIR}/design/fonts/*)
foreach(file IN LISTS copied)
  add_test(NAME example_watch_font_${file}
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_SOURCE_DIR}/design/fonts/${file}
                   ${PROJECT_SOURCE_DIR}/site/media/fonts/${file})
endforeach()

# The parts of the watch's port to the ESP32-S3 that know no board are checked on the desk: what the satellite
# receiver's text says, what the weather service answers, and what a card's first sector tells, and the map's tile files.
set(port ${PROJECT_SOURCE_DIR}/ports/esp32s3_amoled_175)
add_executable(board_place_text ${port}/board/tests/place_text.cpp ${port}/board/place_text.cpp)
target_include_directories(board_place_text PRIVATE ${port}/board/include)
add_executable(board_forecast ${port}/watch/tests/forecast.cpp ${port}/watch/main/forecast.cpp)
target_include_directories(board_forecast PRIVATE ${port}/watch/main)
add_executable(board_local_clock ${port}/board/tests/local_clock.cpp ${port}/board/local_clock.cpp)
target_include_directories(board_local_clock PRIVATE ${port}/board/include)
target_compile_features(board_local_clock PRIVATE cxx_std_26)
add_executable(board_joining ${port}/board/tests/joining.cpp)
target_include_directories(board_joining PRIVATE ${port}/board/include)
target_compile_features(board_joining PRIVATE cxx_std_26)
add_executable(board_networks ${port}/board/tests/networks.cpp)
target_include_directories(board_networks PRIVATE ${port}/board/include)
target_compile_features(board_networks PRIVATE cxx_std_26)
add_executable(board_day_steps ${port}/board/tests/day_steps.cpp)
target_include_directories(board_day_steps PRIVATE ${port}/board/include)
target_compile_features(board_day_steps PRIVATE cxx_std_26)
add_executable(board_asked_again ${port}/board/tests/asked_again.cpp)
target_include_directories(board_asked_again PRIVATE ${port}/board)
target_compile_features(board_asked_again PRIVATE cxx_std_26)
add_executable(board_wrist_seen ${port}/board/tests/wrist_seen.cpp)
target_include_directories(board_wrist_seen PRIVATE ${port}/board ${port}/board/include)
target_compile_features(board_wrist_seen PRIVATE cxx_std_26)
add_executable(board_panel_parts ${port}/board/tests/panel_parts.cpp)
target_include_directories(board_panel_parts PRIVATE ${port}/board)
target_compile_features(board_panel_parts PRIVATE cxx_std_26)
add_executable(board_power_state ${port}/board/tests/power_state.cpp)
target_include_directories(board_power_state PRIVATE ${port}/board ${port}/board/include)
target_compile_features(board_power_state PRIVATE cxx_std_26)
add_executable(board_touch_report ${port}/board/tests/touch_report.cpp)
target_include_directories(board_touch_report PRIVATE ${port}/board/include)
target_link_libraries(board_touch_report PRIVATE cppreflectui::cppreflectui)
add_executable(board_png_rows ${port}/watch/tests/png_rows.cpp ${port}/watch/main/png_rows.cpp)
target_include_directories(board_png_rows PRIVATE ${port}/watch/main)
target_link_libraries(board_png_rows PRIVATE cppreflectui::cppreflectui)
target_compile_options(board_png_rows PRIVATE --embed-dir=${port}/watch/tests)
target_compile_features(board_png_rows PRIVATE cxx_std_26)
# The fuzz target of those rows, with a plain main: its corpus, and every input that a fuzzer finds
# later, is replayed under every preset, the sanitizers among them. fuzz/afl.sh fuzzes it with coverage.
add_executable(fuzz_tile_rows_replay ${PROJECT_SOURCE_DIR}/fuzz/tile_rows.cpp ${PROJECT_SOURCE_DIR}/fuzz/replay_main.cpp
                                     ${port}/watch/main/png_rows.cpp)
target_include_directories(fuzz_tile_rows_replay PRIVATE ${port}/watch/main)
target_link_libraries(fuzz_tile_rows_replay PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
target_compile_features(fuzz_tile_rows_replay PRIVATE cxx_std_26)
file(GLOB WATCH_TILE_CORPUS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/fuzz/corpus/tile_rows/*)
add_test(NAME fuzz_corpus_tile_rows COMMAND fuzz_tile_rows_replay ${WATCH_TILE_CORPUS})
# The fuzz targets of the weather's answer and of the receiver's text, replayed in the same way. They are
# plain C++, so Clang fuzzes them with coverage every night (fuzz-json in nightly.yml).
add_executable(fuzz_weather_answer_replay ${PROJECT_SOURCE_DIR}/fuzz/weather_answer.cpp
                                          ${PROJECT_SOURCE_DIR}/fuzz/replay_main.cpp ${port}/watch/main/forecast.cpp)
target_include_directories(fuzz_weather_answer_replay PRIVATE ${port}/watch/main)
target_link_libraries(fuzz_weather_answer_replay PRIVATE cppreflectui_warnings)
file(GLOB WATCH_WEATHER_CORPUS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/fuzz/corpus/weather_answer/*)
add_test(NAME fuzz_corpus_weather_answer COMMAND fuzz_weather_answer_replay ${WATCH_WEATHER_CORPUS})
add_executable(fuzz_place_text_replay ${PROJECT_SOURCE_DIR}/fuzz/place_text.cpp ${PROJECT_SOURCE_DIR}/fuzz/replay_main.cpp
                                      ${port}/board/place_text.cpp)
target_include_directories(fuzz_place_text_replay PRIVATE ${port}/board/include)
target_link_libraries(fuzz_place_text_replay PRIVATE cppreflectui_warnings)
file(GLOB WATCH_PLACE_TEXT_CORPUS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/fuzz/corpus/place_text/*)
add_test(NAME fuzz_corpus_place_text COMMAND fuzz_place_text_replay ${WATCH_PLACE_TEXT_CORPUS})
add_executable(watch_letters tests/letters.cpp)
target_link_libraries(watch_letters PRIVATE watch_pages)
# The tile arithmetic of the map knows no screen either.
add_executable(watch_tiles tests/tiles.cpp tiles.cpp)
target_compile_features(watch_tiles PRIVATE cxx_std_26)  # the editor check reads the file with these flags
add_executable(watch_route tests/route.cpp route.cpp)
target_compile_features(watch_route PRIVATE cxx_std_26)
add_executable(watch_guidance_words tests/guidance_words.cpp guidance_words.cpp)
target_compile_features(watch_guidance_words PRIVATE cxx_std_26)
add_executable(watch_guidance tests/guidance.cpp guidance.cpp route.cpp)
target_compile_features(watch_guidance PRIVATE cxx_std_26)
# What the route service is asked, and what it answers.
add_executable(board_route_answer ${port}/watch/tests/route_answer.cpp ${port}/watch/main/route_answer.cpp route.cpp)
target_include_directories(board_route_answer PRIVATE ${port}/watch/main ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(board_route_answer PRIVATE cppreflectui::cppreflectui)
add_executable(watch_typed tests/typed.cpp)
target_compile_features(watch_typed PRIVATE cxx_std_26)
add_executable(board_link_text ${port}/board/tests/link_text.cpp)
target_include_directories(board_link_text PRIVATE ${port}/board)
target_compile_features(board_link_text PRIVATE cxx_std_26)
add_executable(watch_calendar tests/calendar.cpp calendar.cpp)
target_link_libraries(watch_calendar PRIVATE cppreflectui::cppreflectui)
add_executable(board_tile_store ${port}/watch/tests/tile_store.cpp ${port}/watch/main/tile_store.cpp)
target_include_directories(board_tile_store PRIVATE ${port}/watch/main ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(board_tile_store PRIVATE cxx_std_26)
add_executable(board_hardware_file ${port}/watch/tests/hardware_file.cpp)
target_include_directories(board_hardware_file PRIVATE ${port}/watch/main)
target_compile_features(board_hardware_file PRIVATE cxx_std_26)
add_executable(board_card_sector ${port}/board/tests/card_sector.cpp)
target_include_directories(board_card_sector PRIVATE ${port}/board)
# The music of the card: what an MP3 file says of itself, and the ring and the playlist's rules.
add_executable(board_mp3_file ${port}/board/tests/mp3_file.cpp ${port}/board/mp3_file.cpp)
target_include_directories(board_mp3_file PRIVATE ${port}/board/include)
target_compile_features(board_mp3_file PRIVATE cxx_std_26)
add_executable(board_song_stream ${port}/board/tests/song_stream.cpp)
target_include_directories(board_song_stream PRIVATE ${port}/board/include)
target_compile_features(board_song_stream PRIVATE cxx_std_26)
add_executable(board_told_song ${port}/board/tests/told_song.cpp)
target_include_directories(board_told_song PRIVATE ${port}/board)
target_compile_features(board_told_song PRIVATE cxx_std_26)
add_executable(board_drawable ${port}/watch/tests/drawable.cpp ${port}/watch/main/drawable.cpp)
target_include_directories(board_drawable PRIVATE ${port}/watch/main ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(board_drawable PRIVATE cxx_std_26)
# The calendar: which entries of an iCalendar file fall on the days the agenda shows.
add_executable(board_ical ${port}/watch/tests/ical.cpp ${port}/watch/main/ical.cpp)
target_include_directories(board_ical PRIVATE ${port}/watch/main)
target_compile_features(board_ical PRIVATE cxx_std_26)
foreach(check board_link_text watch_calendar board_ical board_local_clock board_place_text board_forecast board_png_rows watch_letters watch_tiles board_card_sector board_touch_report board_tile_store board_hardware_file board_mp3_file board_song_stream board_told_song board_drawable board_joining board_networks watch_typed board_power_state board_asked_again board_day_steps watch_route watch_guidance board_route_answer watch_guidance_words board_wrist_seen board_panel_parts)
  target_link_libraries(${check} PRIVATE cppreflectui_warnings)
  add_test(NAME ${check} COMMAND ${check})
endforeach()
