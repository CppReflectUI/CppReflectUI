# The coffee machine of the tutorial (docs/tutorial.md): one whole
# program for each step, each of which writes the picture of its step.
foreach(step 1-screen 2-values 3-pages 4-time 5-design)
  string(REGEX MATCH "^[0-9]+" number ${step})
  set(target coffee_${number})
  # Each font is drawn in a file of its own, font_text_<name>.cpp, beside main.cpp.
  file(GLOB fonts CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${step}/font_*.cpp)
  add_executable(${target} ${step}/main.cpp ${fonts})
  target_link_libraries(${target} PRIVATE cppreflectui::cppreflectui cppreflectui_warnings mp-units::mp-units)
  target_compile_options(${target} PRIVATE --embed-dir=${CMAKE_CURRENT_SOURCE_DIR}/${step})
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${target}_out)
  add_test(NAME example_${target} COMMAND ${target} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${target}_out)
  # The picture of the step is the one the tutorial shows. LVGL v10 may draw other pixels.
  if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
    set_tests_properties(example_${target} PROPERTIES FIXTURES_SETUP ${target}_picture)
    add_test(NAME example_${target}_picture
             COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/${target}_out/${target}.png
                     ${PROJECT_SOURCE_DIR}/docs/media/coffee-${number}.png)
    set_tests_properties(example_${target}_picture PROPERTIES FIXTURES_REQUIRED ${target}_picture)
  endif()
endforeach()

# The machine's typeface is a copy of the site's Barlow, beside each design that embeds it:
# every file of such a folder must equal the site's file of the same name.
foreach(copy 1-screen/fonts 2-values/fonts 3-pages/fonts 4-time/fonts 5-design/fonts 6-files/design/fonts 7-service/design/fonts)
  string(REGEX MATCH "^[0-9]+" number ${copy})
  file(GLOB copied RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/${copy} ${CMAKE_CURRENT_SOURCE_DIR}/${copy}/*)
  foreach(file IN LISTS copied)
    add_test(NAME example_coffee_${number}_font_${file}
             COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_SOURCE_DIR}/${copy}/${file}
                     ${PROJECT_SOURCE_DIR}/site/media/fonts/${file})
  endforeach()
endforeach()

# A step in files of its own: `main` writes the pictures, and the pages are one library, so the
# window does not compile them again. The other arguments are the files of the pages.
function(coffee_files number folder)
  set(dir ${CMAKE_CURRENT_SOURCE_DIR}/${folder})
  set(target coffee_${number})
  list(TRANSFORM ARGN PREPEND ${dir}/)
  add_library(${target}_pages OBJECT ${ARGN})
  target_link_libraries(${target}_pages PUBLIC cppreflectui::cppreflectui cppreflectui_warnings mp-units::mp-units)
  add_executable(${target} ${dir}/main.cpp)
  target_link_libraries(${target} PRIVATE ${target}_pages)
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${target}_out)
  add_test(NAME example_${target} COMMAND ${target} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${target}_out)
  if(CPPREFLECTUI_BUILD_WINDOW_EXAMPLES)  # the window needs SDL2
    add_executable(${target}_window ${dir}/platform/window.cpp)
    target_link_libraries(${target}_window PRIVATE ${target}_pages cppreflectui_sdl_window)
  endif()
endfunction()

# A picture that the program of step `number` writes, compared with one the tutorial shows.
function(coffee_picture number picture reference)
  if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
    set_tests_properties(example_coffee_${number} PROPERTIES FIXTURES_SETUP coffee_${number}_pictures)
    add_test(NAME example_${picture}_picture
             COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/coffee_${number}_out/${picture}.png
                     ${PROJECT_SOURCE_DIR}/docs/media/${reference})
    set_tests_properties(example_${picture}_picture PROPERTIES FIXTURES_REQUIRED coffee_${number}_pictures)
  endif()
endfunction()

# Step 4 shows the finished cup at 3 x target: its settings let the compiler decode that picture.
cppreflectui_settings(coffee_4 4-time/cppreflectui.json)
coffee_picture(4 coffee_4_enjoy coffee-4-enjoy.png)

# Step 5 is step 4 with icons: the same settings, and two more pictures.
cppreflectui_settings(coffee_5 5-design/cppreflectui.json)
coffee_picture(5 coffee_5_cup coffee-5-cup.png)
coffee_picture(5 coffee_5_enjoy coffee-5-enjoy.png)

# Step 6 is the program of step 5 split into files: the pictures are step 5's. Its settings are
# step 5's too, for the file that decodes the finished cup.
coffee_files(6 6-files shell.cpp screens/drinks.cpp screens/cup.cpp screens/brewing.cpp screens/enjoy.cpp
             design/font_text_caption.cpp design/font_text_body.cpp design/font_text_title.cpp
             design/font_text_currency.cpp design/font_text_label.cpp design/font_text_overline.cpp
             design/font_text_price.cpp design/font_text_numeral.cpp design/font_text_numeral_large.cpp
             design/font_icon_mark.cpp design/font_icon_small.cpp
             images/image_espresso_72.cpp images/image_lungo_72.cpp images/image_cappuccino_72.cpp
             images/image_latte_72.cpp)
cppreflectui_settings(coffee_6 6-files/cppreflectui.json)
if(TARGET coffee_6_window)
  cppreflectui_settings(coffee_6_window 6-files/cppreflectui.json)
endif()
coffee_picture(6 coffee_6 coffee-5.png)
coffee_picture(6 coffee_6_cup coffee-5-cup.png)
coffee_picture(6 coffee_6_enjoy coffee-5-enjoy.png)

# Step 7 adds the service page and the mode, and the program's settings, which apply to the pages
# too. Its pictures are its own: the drinks with the gear, and the service page as it opens,
# scrolled to Display, and in the dark mode.
coffee_files(7 7-service shell.cpp screens/drinks.cpp screens/cup.cpp screens/brewing.cpp screens/enjoy.cpp
             screens/service.cpp
             design/font_text_caption.cpp design/font_text_body.cpp design/font_text_title.cpp
             design/font_text_currency.cpp design/font_text_label.cpp design/font_text_overline.cpp
             design/font_text_price.cpp design/font_text_numeral.cpp design/font_text_numeral_large.cpp
             design/font_icon_mark.cpp design/font_icon_small.cpp design/font_icon_medium.cpp
             images/image_espresso_72.cpp images/image_lungo_72.cpp images/image_cappuccino_72.cpp
             images/image_latte_72.cpp)
cppreflectui_settings(coffee_7 7-service/cppreflectui.json)
if(TARGET coffee_7_window)
  cppreflectui_settings(coffee_7_window 7-service/cppreflectui.json)
endif()
coffee_picture(7 coffee_7 coffee-7.png)
coffee_picture(7 coffee_7_service coffee-7-service.png)
coffee_picture(7 coffee_7_service_display coffee-7-service-display.png)
coffee_picture(7 coffee_7_service_dark coffee-7-service-dark.png)

# The scenarios of step 7 and what is made of them: the features as a file, one test for each
# journey, their report and the user manual (docs/features.md, docs/scenarios.md, docs/manual.md).
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_executable(coffee_7_scenarios 7-service/scenarios/main.cpp 7-service/scenarios/user.cpp
               7-service/scenarios/drinks.cpp 7-service/scenarios/brewing.cpp 7-service/scenarios/service.cpp)
target_link_libraries(coffee_7_scenarios PRIVATE coffee_7_pages)
cppreflectui_settings(coffee_7_scenarios 7-service/cppreflectui.json)
cppreflectui_features_data(coffee_7_features PROGRAM coffee_7_scenarios ARGUMENT --features
                           DATA 7-service/features.json)
cppreflectui_feature_scenarios(coffee_7_journeys DATA 7-service/features.json)
set(coffee_7_runs ${CMAKE_CURRENT_BINARY_DIR}/coffee_7_runs)
set(coffee_7_pictures ${coffee_7_runs}/screenshots)
file(MAKE_DIRECTORY ${coffee_7_pictures})
set(coffee_7_tests)
foreach(journey IN LISTS coffee_7_journeys)
  add_test(NAME coffee_7_scenario_${journey}
           COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/scenario_report.py --check
                   --log ${coffee_7_runs}/${journey}.log --screenshots ${coffee_7_pictures}
                   --run $<TARGET_FILE:coffee_7_scenarios> --screenshots ${coffee_7_pictures} ${journey})
  list(APPEND coffee_7_tests coffee_7_scenario_${journey})
endforeach()
if(coffee_7_tests)
  set(coffee_7_report ${CMAKE_CURRENT_BINARY_DIR}/coffee_7_report)
  cppreflectui_scenario_report(coffee_7_scenario_report RUNS ${coffee_7_runs} OUT ${coffee_7_report}
                               SCREENSHOTS ${coffee_7_pictures} AFTER ${coffee_7_tests})
  # LVGL v10 may draw other pixels than the manual's pictures.
  if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
    cppreflectui_manual(coffee_7_manual PAGE 7-service/manual/README.md FEATURES 7-service/features.json
                        RUN ${coffee_7_report}/run.json SCREENSHOTS ${coffee_7_pictures}
                        REPORT coffee_7_scenario_report)
  endif()
endif()
