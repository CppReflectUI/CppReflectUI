# Where #embed finds the test data.
add_library(cppreflectui_test_data INTERFACE)
target_compile_options(cppreflectui_test_data INTERFACE --embed-dir=${CMAKE_CURRENT_SOURCE_DIR}/data)
# The Barlow files of the site are the test fonts: `#embed "fonts/Barlow-Medium.ttf"`.
target_compile_options(cppreflectui_test_data INTERFACE --embed-dir=${PROJECT_SOURCE_DIR}/site/media)
# The compile-fail tests that use quantities need mp-units too.
target_link_libraries(cppreflectui_test_data INTERFACE mp-units::mp-units)

include(${PROJECT_SOURCE_DIR}/cmake/compile_fail.cmake)

function(cppreflectui_test name)
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

# A file that must not compile, and the message the user must see.
# The test runs the compiler itself, with the flags of the target fail_<name>, and only
# as far as the errors (-fsyntax-only). It does not go through `cmake --build`: two of
# those cannot run in one build directory at once, and these tests are most of the
# suite, so ctest must be able to run them side by side.
function(cppreflectui_compile_fail name message)
  set(target fail_${name})
  add_library(${target} OBJECT EXCLUDE_FROM_ALL fail/${name}.cpp)
  target_link_libraries(${target} PRIVATE cppreflectui::cppreflectui cppreflectui_test_data)
  add_test(NAME ${target}
           COMMAND ${CMAKE_CXX_COMPILER} ${CMAKE_CXX26_EXTENSION_COMPILE_OPTION} -fsyntax-only
                   "$<LIST:TRANSFORM,$<TARGET_PROPERTY:${target},INCLUDE_DIRECTORIES>,PREPEND,-I>"
                   "$<LIST:TRANSFORM,$<TARGET_PROPERTY:${target},COMPILE_DEFINITIONS>,PREPEND,-D>"
                   "$<TARGET_PROPERTY:${target},COMPILE_OPTIONS>"
                   ${CMAKE_CURRENT_SOURCE_DIR}/fail/${name}.cpp
           COMMAND_EXPAND_LISTS)
  set_tests_properties(${target} PROPERTIES PASS_REGULAR_EXPRESSION "${message}" LABELS compile-fail)
  set_property(GLOBAL APPEND PROPERTY CPPREFLECTUI_COMPILE_FAIL_TESTS ${target})
endfunction()

# The same, for a message that the library writes: the text is the whole message, as the user reads it, and the
# test fails when the message differs or has text after it (cmake/compile_fail.cmake says how a text becomes a
# regular expression). `form` is where GCC prints it: constexpr (a consteval error), static_assert or deleted.
# The text is kept in the test's properties for tools/compile_fail_messages.py.
function(cppreflectui_compile_fail_message name form text)
  cppreflectui_message_regex(regex "${form}" "${text}")
  cppreflectui_compile_fail(${name} "${regex}")
  set_tests_properties(fail_${name} PROPERTIES CPPREFLECTUI_MESSAGE "${text}" CPPREFLECTUI_MESSAGE_FORM "${form}")
endfunction()

# The lists of LVGL's widget sizes that page memory sums a block from (CPPREFLECTUI_PAGE_MEMORY).
add_test(NAME page_sizes_lists COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_page_sizes.py)
cppreflectui_compile_fail_message(page_sizes_unlisted_widget constexpr "CPPREFLECTUI_PAGE_MEMORY: there is no size for the widget 'label'. Add it to widget_sizes in the lib/page_memory/page_sizes_*.cpp of your LVGL version.")
cppreflectui_test(smoke)
# LVGL with flex left out: CppReflectUI compiles, and crui::row says what it needs (docs/research/size-vs-c.md, change 8).
# It is compiled with these settings and run, but builds nothing: the LVGL it links has flex.
add_executable(no_flex no_flex.cpp)
target_link_libraries(no_flex PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME no_flex COMMAND no_flex)
target_compile_definitions(no_flex PRIVATE LV_USE_FLEX=0 LV_USE_LIST=0 LV_USE_MENU=0)  # LVGL needs flex for its list and menu
# CppReflectUI compiles with link-time optimization: GCC 16 cannot stream a structured binding pack (GCC bug 123970), so
# the run-time code has none. Compiled only: the link of an LTO program is the platform's.
add_library(lto OBJECT lto.cpp)
target_link_libraries(lto PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
set_source_files_properties(lto.cpp PROPERTIES COMPILE_OPTIONS "-fno-analyzer;-flto")
cppreflectui_test(icons)
cppreflectui_test(icons_font)
# The search of an icon's name under a fixed operation limit: it needed 24,659 operations on 2026-11-28,
# a search that reads the lines one by one 2.6 to 3.5 million. The limit is about twice the need.
cppreflectui_test(icons_search)
set_source_files_properties(icons_search.cpp PROPERTIES COMPILE_OPTIONS "-fno-analyzer;-fconstexpr-ops-limit=50000")
cppreflectui_test(api_helpers)
cppreflectui_test(nearest)
cppreflectui_test(all_header)
# The settings reader, and a program whose settings come from a file.
cppreflectui_test(settings)
cppreflectui_test(json_fault)
add_library(settings_library STATIC settings/library.cpp)
target_link_libraries(settings_library PUBLIC cppreflectui::cppreflectui PRIVATE cppreflectui_warnings)
add_executable(settings_file settings_file.cpp)
target_link_libraries(settings_file PRIVATE settings_library cppreflectui_warnings)
cppreflectui_settings(settings_file settings/project.json)
add_test(NAME settings_file COMMAND settings_file)
# The check before the link: an object with the mark of other settings stops it.
add_library(settings_marks OBJECT settings/mark_a.cpp settings/mark_b.cpp)
file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/settings_marks_all.txt
     CONTENT "$<JOIN:$<TARGET_OBJECTS:settings_marks>,\n>\n")
file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/settings_marks_own.txt
     CONTENT "$<LIST:FILTER,$<TARGET_OBJECTS:settings_marks>,INCLUDE,mark_a>\n")
foreach(case all own)
  add_test(NAME settings_scan_${case}
           COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DHASH=aaaaaaaaaaaaaaaa -DNAME=cppreflectui.json
                   -DLIST=${CMAKE_CURRENT_BINARY_DIR}/settings_marks_${case}.txt -P ${PROJECT_SOURCE_DIR}/cmake/settings_scan.cmake)
endforeach()
set_tests_properties(settings_scan_all PROPERTIES PASS_REGULAR_EXPRESSION
  "mark_b.cpp.o was compiled with other settings \\(cppreflectui_settings_bbbbbbbbbbbbbbbb\\) than this program, whose settings file is cppreflectui.json")
# The presets of the setup skill (skills/settings): each builds and runs the example.
set(CPPREFLECTUI_SETTINGS_EXAMPLE ${CMAKE_CURRENT_SOURCE_DIR}/../examples/settings)
foreach(preset desktop microcontroller browser)
  add_executable(settings_${preset} ${CPPREFLECTUI_SETTINGS_EXAMPLE}/main.cpp)
  target_link_libraries(settings_${preset} PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
  cppreflectui_settings(settings_${preset} ${CPPREFLECTUI_SETTINGS_EXAMPLE}/presets/${preset}.json)
  add_test(NAME examples_settings_${preset} COMMAND settings_${preset})
endforeach()
# The restrictions change no code: one file with none and with all of them.
add_library(settings_cost_open OBJECT settings_zero_cost.cpp)
add_library(settings_cost_closed OBJECT settings_zero_cost.cpp)
target_compile_options(settings_cost_closed PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/settings/all_forbidden.hpp)
foreach(target settings_cost_open settings_cost_closed)
  target_link_libraries(${target} PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
  target_compile_options(${target} PRIVATE -O2 -g0)
endforeach()
add_test(NAME settings_zero_cost
         COMMAND ${CMAKE_COMMAND} -DOBJDUMP=${CMAKE_OBJDUMP} -DNM=${CMAKE_NM}
                 "-DOPEN=$<TARGET_OBJECTS:settings_cost_open>" "-DCLOSED=$<TARGET_OBJECTS:settings_cost_closed>"
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/settings_same_objects.cmake)
# The library in a program without exceptions and run-time type information.
cppreflectui_test(no_exceptions)
target_compile_options(no_exceptions PRIVATE -fno-exceptions -fno-rtti)
cppreflectui_test(l1_views)
cppreflectui_test(json)
cppreflectui_test(runtime_ui)
cppreflectui_test(match)
cppreflectui_test(for_each)
cppreflectui_test(mounted_storage)
cppreflectui_test(mount_gone)
cppreflectui_test(pointer)
cppreflectui_test(press_through)
cppreflectui_test(scenario)
cppreflectui_test(scenario_fingers)
# The host of scenarios writes pictures: the test gets a directory of its own.
add_executable(scenario_host scenario_host.cpp)
target_link_libraries(scenario_host PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME scenario_host COMMAND scenario_host ${CMAKE_CURRENT_BINARY_DIR}/scenario_host_out)
cppreflectui_test(png_pixels)
cppreflectui_test(pointer_parts)
cppreflectui_test(encoder)
cppreflectui_test(encoder_internals)
# Calling a feed that leads to no pointer ends the program.
add_test(NAME pointer_parts_violation_feed_of_nothing
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:pointer_parts> -DCASE=feed_of_nothing
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
cppreflectui_test(gesture)
cppreflectui_test(gesture_internals)
cppreflectui_test(dragged)
cppreflectui_test(dragged_internals)
foreach(case nothing_moves limits_out_of_order limit_in_percent)
  add_test(NAME dragged_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dragged> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# Two fingers (crui/touch.hpp): the arithmetic of a pinch and a twist, and a touch read by read.
cppreflectui_test(touch)
# Feeding a feed that leads to no touch ends the program.
foreach(case feed_of_nothing report_of_nothing)
  add_test(NAME touch_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:touch> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(pinch)
cppreflectui_test(dragged_two)
# A scale with no size or with its limits the wrong way round, and a percentage under two fingers, end the program.
foreach(case limits_out_of_order no_size percent_under_two_fingers too_large negative_size percent_under_a_twist)
  add_test(NAME dragged_two_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:dragged_two> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# A wait on a widget that is none, and a wait armed by no task, end the program.
foreach(case swipe_of_nothing hold_of_nothing swipe_without_task hold_without_task)
  add_test(NAME gesture_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:gesture_internals> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(input_queue)
# back() of an empty queue ends the program.
add_test(NAME input_queue_violation_back_of_empty
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:input_queue> -DCASE=back_of_empty
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
# The application's loop: sources, a window that feeds a pointer and closes, a hidden display.
cppreflectui_test(app_loop)
foreach(case display_of_c_display display_of_no_widget)
  add_test(NAME app_loop_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:app_loop> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# The application of examples/window, fed by a crui::pointer as its window feeds it.
cppreflectui_test(window_app)
# The host build of examples/wasm: its platform and host program with each application,
# replaying the application's script. The nightly job builds the same sources for
# WebAssembly and compares the frames; this run catches a library change that breaks them.
foreach(application counter bounce)
  set(script_inc ${CMAKE_CURRENT_BINARY_DIR}/wasm_${application}/script.inc)
  add_custom_command(OUTPUT ${script_inc}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/wasm_${application}
    COMMAND python3 ${PROJECT_SOURCE_DIR}/tools/wasm/make-script.py
            ${PROJECT_SOURCE_DIR}/examples/wasm/${application}/script.json > ${script_inc}
    DEPENDS ${PROJECT_SOURCE_DIR}/examples/wasm/${application}/script.json ${PROJECT_SOURCE_DIR}/tools/wasm/make-script.py)
  add_executable(wasm_host_${application} ${PROJECT_SOURCE_DIR}/examples/wasm/platform.cpp
                 ${PROJECT_SOURCE_DIR}/examples/wasm/host_main.cpp ${script_inc})
  target_include_directories(wasm_host_${application} PRIVATE ${PROJECT_SOURCE_DIR}/examples/wasm/${application}
                             ${PROJECT_SOURCE_DIR}/examples/wasm ${CMAKE_CURRENT_BINARY_DIR}/wasm_${application})
  target_compile_options(wasm_host_${application} PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/wasm/${application})
  target_link_libraries(wasm_host_${application} PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
  add_test(NAME wasm_host_${application}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:wasm_host_${application}>
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/run_quiet.cmake)
endforeach()
# A polled pointer without a function ends the program.
add_test(NAME pointer_violation_no_function
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:pointer> -DCASE=no_function
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
target_link_libraries(mounted_storage PRIVATE cppreflectui_test_data)  # look_tokens.json
cppreflectui_test(one_of)
cppreflectui_test(one_of_region)
cppreflectui_test(deferred)
cppreflectui_test(shown)
cppreflectui_test(shown_transitions)
# The way back plays .enter_back and .leave_back; the pictures are half way through a slide each way.
add_executable(shown_direction shown_direction.cpp)
target_link_libraries(shown_direction PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME shown_direction COMMAND shown_direction A:${CMAKE_CURRENT_SOURCE_DIR}/ref/shown_direction_forward.png
                                                      A:${CMAKE_CURRENT_SOURCE_DIR}/ref/shown_direction_back.png
                                                      A:${CMAKE_CURRENT_SOURCE_DIR}/ref/shown_direction_top.png)
cppreflectui_test(shown_kept)
# Settings that outlive the program: crui::keeper over a store that the test holds.
cppreflectui_test(keep)
add_test(NAME keep_violation_outside
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:keep> -DCASE=outside
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
# A screen that dims and goes off while nobody looks at it: crui::screen_rest, and the inputs that only wake it.
cppreflectui_test(screen_rest)
foreach(case twice two no_time)
  add_test(NAME screen_rest_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:screen_rest> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# The features of a program as the compiler reads them: cases, journeys and the check that each case has one.
cppreflectui_test(features)
# The same as one JSON document, for the tools that are no C++ (crui/features_json.hpp).
cppreflectui_test(features_json)
# A screen with a history: crui::navigator, its pages and the gesture that goes back.
cppreflectui_test(navigator)
foreach(case close_home close_no_screen go_no_screen replace_no_screen home_no_screen state_page_on_left)
  add_test(NAME navigator_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:navigator> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# On a display with room for pictures and a panel that shows them, pages slide as pictures.
cppreflectui_test(shown_pictures)
cppreflectui_test(frame_pictures)
# A display with room for whole frames hands its panel each frame in one piece.
cppreflectui_test(whole_frames)
cppreflectui_test(settled)
# A wrong call on a slot ends the program: unmount() of an empty slot, the handle of a tree
# that is not mounted (also after an arm switched the slot), error() of a slot that holds one.
foreach(case unmount_empty get_other held_after_remount error_of_mounted)
  add_test(NAME one_of_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:one_of> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# unmount() of a tree that is not mounted, mount() of one that is, a view of a tree that is not mounted, and
# mount_in() in memory that is too small or not aligned, end the program.
foreach(case unmount_not_mounted mount_twice unmount_after_parent get_not_mounted mount_in_too_small mount_in_misaligned)
  add_test(NAME mounted_storage_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:mounted_storage> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(look)
cppreflectui_test(start_style)
cppreflectui_test(style_add)
target_link_libraries(look PRIVATE cppreflectui_test_data)
# A look whose styles follow the mode of a display; the pictures are both modes.
add_executable(mode_look mode_look.cpp)
target_link_libraries(mode_look PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME mode_look COMMAND mode_look A:${CMAKE_CURRENT_SOURCE_DIR}/ref/mode_look_day.png
                                          A:${CMAKE_CURRENT_SOURCE_DIR}/ref/mode_look_dark.png)
# Two files of one program name looks, with the registration in a header they share.
add_executable(look_link look_link_main.cpp look_link_cards.cpp)
target_link_libraries(look_link PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME look_link COMMAND look_link)
# Fonts drawn in files of their own: two files draw one font each, a third names them.
add_executable(fonts_split fonts_split_main.cpp fonts_split_label.cpp fonts_split_small.cpp)
target_link_libraries(fonts_split PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME fonts_split COMMAND fonts_split)
# The build checks that every font a program names has a file that draws it (tools/check_fonts.py).
add_test(NAME check_fonts_tool COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_fonts.py)
# A program can forbid texts in what it ships (cmake/forbid_text.cmake).
add_test(NAME check_no_text_tool COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_no_text.py)
add_test(NAME list_sample_texts_tool COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_list_sample_texts.py)
# A build fails for an allocation that nobody listed (cmake/check_allocations.cmake).
add_test(NAME check_allocations_tool COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_allocations.py)
add_test(NAME check_fonts_program
         COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_fonts.py ${CMAKE_CURRENT_SOURCE_DIR}/fonts_split_main.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/fonts_split_label.cpp ${CMAKE_CURRENT_SOURCE_DIR}/fonts_split_small.cpp)
add_test(NAME check_fonts_missing
         COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_fonts.py ${CMAKE_CURRENT_SOURCE_DIR}/fonts_split_main.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/fonts_split_label.cpp)
set_tests_properties(check_fonts_missing PROPERTIES PASS_REGULAR_EXPRESSION
                     "fonts_split_main.cpp:[0-9]+: the font 'text.small' has no file that draws it. Add font_text_small.cpp")
cppreflectui_test(state)
cppreflectui_test(units)
cppreflectui_test(values)
# An angle that breaks its contract at run time ends the program.
foreach(case fraction number whole)
  add_test(NAME units_decidegrees_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:units> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
target_link_libraries(state PRIVATE mp-units::mp-units)
cppreflectui_test(computed)
cppreflectui_test(concepts)
target_link_libraries(concepts PRIVATE mp-units::mp-units)
cppreflectui_test(handlers)
cppreflectui_test(lists)
cppreflectui_test(lists_selection)
target_link_libraries(lists_selection PRIVATE cppreflectui_test_data)
cppreflectui_test(each_visible)
# A handler of a row changes the list while the window sets its rows: the list's precondition.
foreach(case adds_while_shown erases_while_shown)
  add_test(NAME each_visible_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:each_visible> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# An index out of range, or a list changed while its views follow a change, ends the program.
foreach(case index erase move move_from_end move_from_far move_to_end insert set telling)
  add_test(NAME lists_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:lists> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
target_link_libraries(computed PRIVATE mp-units::mp-units)
cppreflectui_test(state_plain)
cppreflectui_test(watchers)
cppreflectui_test(angle_units)
cppreflectui_test(task)
cppreflectui_test(static_text)
cppreflectui_test(setter_order)
cppreflectui_test(bind_layout)
cppreflectui_test(sized_font)
target_sources(sized_font PRIVATE sized_font_file.cpp)
target_link_libraries(sized_font PRIVATE cppreflectui_test_data)  # the Barlow file
cppreflectui_test(options)
add_executable(set_violation set_violation.cpp)
target_link_libraries(set_violation PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
# A property of several values given a state in view.set, a style value bound there, and set<"value", "range"> of no
# widget, end the program.
foreach(case several_values names_of_nothing bound_style_value)
  add_test(NAME set_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:set_violation> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# LVGL says which setters take options separated by line breaks in its doc comments; the names
# that CppReflectUI goes by must agree with them.
cppreflectui_test(options_docs)
cppreflectui_test(api_table)
# A state of an enum given to set() at run time breaks its contract.
add_test(NAME options_violation_enum_state_in_set
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:options> -DCASE=set
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
cppreflectui_test(animate)
# Local style values: of the main part with the plain call, of a part and a state with crui::in.
cppreflectui_test(animate_style)
# An animation moves a state, and what follows the state follows the move.
cppreflectui_test(animate_state)
target_link_libraries(animate_state PRIVATE mp-units::mp-units)
# The short examples that the pages of the docs quote and no example program shows; nothing runs.
cppreflectui_test(docs_examples)
cppreflectui_test(animate_style_violation)
# crui::animate on a part or a state with no widget, no property or two, too long a time, a curve LVGL cannot follow.
foreach(case in_no_widget in_no_property in_two_properties in_too_long in_unusable_curve
             state_mixed_scales state_too_long state_unusable_curve state_end_too_large state_way_too_long
             state_curve_too_far state_start_too_large state_overshoot_past_the_range)
  add_test(NAME animate_style_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:animate_style_violation> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(enum_names)
cppreflectui_test(unsigned_values)
add_test(NAME unsigned_values_violation_negative
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:unsigned_values> -DCASE=negative
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
cppreflectui_test(application)
# The table that the compiler checks text with says what a running LVGL gives its widgets.
cppreflectui_test(lvgl_look)
# Which texts can be read, and that the colours the rule names are the ones LVGL draws.
cppreflectui_test(contrast)
target_sources(contrast PRIVATE contrast_parts.cpp)
cppreflectui_test(contrast_themes)
# A tree on a display with another look than the one its text was checked with ends the program.
foreach(case another_theme no_theme mounted_again)
  add_test(NAME contrast_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:contrast_themes> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# Which widgets a finger can hit, and that LVGL gives each the touch area that the rule counted on.
cppreflectui_test(touch_size)
target_sources(touch_size PRIVATE touch_size_parts.cpp)
# Which characters a font holds, as the compiler reads it and as LVGL looks a glyph up.
cppreflectui_test(glyphs)
target_sources(glyphs PRIVATE glyphs_font.cpp)
target_link_libraries(glyphs PRIVATE cppreflectui_test_data)
cppreflectui_test(theme)
cppreflectui_test(theme_held)
# One theme's styles take the place of another's in the widgets that exist.
cppreflectui_test(theme_restyle)
# A display that follows a state: Signal's day and dark, with the pictures of both, and two themes of different shapes.
add_executable(theme_follow theme_follow.cpp)
target_link_libraries(theme_follow PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
# A mode look's checked layer on buttons whose checked state follows the state the display follows.
add_executable(mode_look_edges mode_look_edges.cpp)
target_link_libraries(mode_look_edges PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME mode_look_edges COMMAND mode_look_edges)
add_executable(mode_look_checked mode_look_checked.cpp)
target_link_libraries(mode_look_checked PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME mode_look_checked COMMAND mode_look_checked)
add_test(NAME theme_follow COMMAND theme_follow A:${CMAKE_CURRENT_SOURCE_DIR}/ref/theme_follow_day.png
                                                A:${CMAKE_CURRENT_SOURCE_DIR}/ref/theme_follow_dark.png)
foreach(case shape one_theme more_themes_than_room fewer_themes_than_values more_themes_than_values following_twice
             constructor_shape no_room_for_the_theme)
  add_test(NAME theme_follow_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:theme_follow> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# Only a build in which the program gives LVGL its heap can run it (preset host-v96-program-heap).
if(CPPREFLECTUI_PROGRAM_HEAP)
  cppreflectui_test(program_heap)
  add_test(NAME program_heap_violation_none
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:program_heap> -DCASE=none
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endif()
# Only a build without LVGL's default theme can run it (preset host-v96-no-theme).
if(CPPREFLECTUI_NO_DEFAULT_THEME)
  cppreflectui_test(no_default_theme)
endif()
cppreflectui_test(scaled_font)
target_link_libraries(scaled_font PRIVATE cppreflectui_test_data)
# A font size is more than nothing.
foreach(case zero negative)
  add_test(NAME scaled_font_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:scaled_font> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(signal)
# Signal's typefaces. LVGL v9.6 and the v10 pin render the same pixels, so one reference
# serves both.
add_executable(signal_type signal_type.cpp)
target_link_libraries(signal_type PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME signal_type COMMAND signal_type A:${CMAKE_CURRENT_SOURCE_DIR}/ref/signal_type_dark.png
                                              A:${CMAKE_CURRENT_SOURCE_DIR}/ref/signal_type_day.png)
# The same test with the fonts linked from cppreflectui::signal_type (crui/signal_fonts.hpp): the same pictures.
add_executable(signal_linked signal_linked.cpp)
target_link_libraries(signal_linked PRIVATE cppreflectui::signal_type cppreflectui_warnings)
add_test(NAME signal_linked COMMAND signal_linked A:${CMAKE_CURRENT_SOURCE_DIR}/ref/signal_type_dark.png
                                                  A:${CMAKE_CURRENT_SOURCE_DIR}/ref/signal_type_day.png)
# Signal's tell-tale lamp colours, a header of its own.
cppreflectui_test(signal_lamps)
# Signal's durations and easings, a header of its own.
cppreflectui_test(signal_motion)
cppreflectui_test(signal_gesture)
# A header embeds only what lies next to it, so crui/signal_type.hpp has its own copies of
# the font files of the site. They must stay the same files.
foreach(file Barlow-Medium.ttf BarlowCondensed-SemiBold.ttf BarlowCondensed-Bold.ttf OFL.txt)
  add_test(NAME signal_type_file_${file}
           COMMAND ${CMAKE_COMMAND} -E compare_files ${PROJECT_SOURCE_DIR}/include/crui/signal/fonts/${file}
                   ${PROJECT_SOURCE_DIR}/site/media/fonts/${file})
endforeach()
target_link_libraries(theme PRIVATE cppreflectui_test_data)
cppreflectui_test(style_selectors)
# A layer of crui::on in a style for another part, and two layered styles merged at run time.
foreach(case part_slot merge)
  add_test(NAME style_selectors_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:style_selectors> -DCASE=${case}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
# LVGL's state is global: a second application ends the program.
add_test(NAME application_violation_twice
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:application> -DCASE=twice
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
# crui::ui_scheduler is the one part that other threads call.
find_package(Threads REQUIRED)
cppreflectui_test(ui_scheduler)
target_link_libraries(ui_scheduler PRIVATE Threads::Threads)

# The agent kit writes its pictures into a directory of its own. It counts the files
# there, so no other test may write into it.
add_executable(agent_kit agent_kit.cpp)
target_link_libraries(agent_kit PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/agent_kit_files)
add_test(NAME agent_kit COMMAND agent_kit ${CMAKE_CURRENT_BINARY_DIR}/agent_kit_files)

# The example host answers a recorded session: it loads a screen, patches it,
# dumps the tree with the new value and writes a screenshot.
set(CPPREFLECTUI_AGENT_EXAMPLE ${CMAKE_CURRENT_SOURCE_DIR}/../examples/agent)
add_executable(mcp_host ${CPPREFLECTUI_AGENT_EXAMPLE}/mcp_host.cpp)
target_link_libraries(mcp_host PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME examples_mcp_host
         COMMAND mcp_host ${CPPREFLECTUI_AGENT_EXAMPLE}/session.jsonl ${CMAKE_CURRENT_BINARY_DIR})
# The server only makes new files, so the screenshot of the last run goes first.
add_test(NAME examples_mcp_host_clean
         COMMAND ${CMAKE_COMMAND} -E rm -f ${CMAKE_CURRENT_BINARY_DIR}/mcp_host_screen.png)
set_tests_properties(examples_mcp_host_clean PROPERTIES FIXTURES_SETUP mcp_host_files)
set_tests_properties(examples_mcp_host PROPERTIES FIXTURES_REQUIRED mcp_host_files
  PASS_REGULAR_EXPRESSION
  "\"id\":1,\"result\":{\"protocolVersion\":\"2025-11-25\".*\"text\":\"loaded\".*\"text\":\"applied\".*value[^0-9]+60.*wrote [^\"]*/mcp_host_screen.png")

# LVGL v9.6 and the v10 pin render the same pixels, so one reference serves both.
add_executable(l2_tree l2_tree.cpp)
target_link_libraries(l2_tree PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME l2_tree COMMAND l2_tree A:${CMAKE_CURRENT_SOURCE_DIR}/ref/slice.png)
# The call form builds the node that the subscript form builds.
cppreflectui_test(call_form)
# The members of a props struct are in the order a tree is written in.
cppreflectui_test(props_order)

# A tree of 112 widgets, and the guard of its compile time. The limit is the number of
# steps the compiler may take in one constant evaluation; GCC's default is 33554432.
# This file needs 5.8 million, on both LVGL versions; the limit below is 6.5 million. With nodes that held a whole
# props struct, as they first did, it needed more than 170 million, and a tree of 100
# widgets took the compiler 8 GB of memory. The limit leaves room for LVGL to grow,
# not for that to come back.
# A file that includes <crui/crui.hpp> and names nothing, under a fixed operation limit: a header
# that does a scan where it is read, in every file, stops it compiling. The largest evaluation
# of such a file needed 12,000 to 14,000 operations on 2026-11-20, once crui/crui.hpp became the core
# (25,000 to 26,000 before); the limit is about twice that, as large_tree's. Raise it only with a measurement:
# python3 tools/compile_report.py --ops build/host-v96 tests/include_only.cpp.
set(cppreflectui_include_only_ops 26000)
cppreflectui_test(include_only)
set_source_files_properties(include_only.cpp PROPERTIES
  COMPILE_OPTIONS "-fno-analyzer;-fconstexpr-ops-limit=${cppreflectui_include_only_ops}")

add_executable(large_tree large_tree.cpp)
target_link_libraries(large_tree PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
# Not for the analyzer: it follows every path through the 112 functions that build this
# tree, which takes it minutes. They are the functions the small trees are built with,
# and those it does check. A source file's options come last, after -fanalyzer, and
# after the limit that CppReflectUI raises for its users: GCC keeps the last one it reads.
set_source_files_properties(large_tree.cpp PROPERTIES
  COMPILE_OPTIONS "-fno-analyzer;-fconstexpr-ops-limit=6500000")
add_test(NAME large_tree COMMAND large_tree)

# A token file whose aliases name the tokens of the files it refers to (crui::tokens_over).
add_executable(tokens_over tokens_over.cpp)
target_link_libraries(tokens_over PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME tokens_over COMMAND tokens_over)
add_executable(tokens_over_values tokens_over_values.cpp)
target_link_libraries(tokens_over_values PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME tokens_over_values COMMAND tokens_over_values)
# A resolver document read by the compiler, with the files it names (crui::resolved_tokens).
add_executable(resolved_tokens resolved_tokens.cpp)
target_link_libraries(resolved_tokens PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME resolved_tokens COMMAND resolved_tokens)
add_executable(resolved_tokens_values resolved_tokens_values.cpp)
target_link_libraries(resolved_tokens_values PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME resolved_tokens_values COMMAND resolved_tokens_values)
add_executable(tokens tokens.cpp)
target_link_libraries(tokens PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME tokens COMMAND tokens A:${CMAKE_CURRENT_SOURCE_DIR}/ref/tokens_dark.png
                                    A:${CMAKE_CURRENT_SOURCE_DIR}/ref/tokens_light.png)

# The example ports, each compared pixel for pixel with LVGL's C original.
set(CPPREFLECTUI_C_EXAMPLES ${lvgl_SOURCE_DIR}/examples/get_started)
add_library(lvgl_c_get_started STATIC EXCLUDE_FROM_ALL
  ${CPPREFLECTUI_C_EXAMPLES}/get_started_hello_world/lv_example_get_started_hello_world.c
  ${CPPREFLECTUI_C_EXAMPLES}/get_started_slider/lv_example_get_started_slider.c
  ${CPPREFLECTUI_C_EXAMPLES}/get_started_styles/lv_example_get_started_styles.c
  ${CPPREFLECTUI_C_EXAMPLES}/lv_example_get_started_button.c)
target_link_libraries(lvgl_c_get_started PRIVATE lvgl::lvgl)
target_compile_definitions(lvgl_c_get_started PRIVATE LV_BUILD_EXAMPLES=1)

set(CPPREFLECTUI_EXAMPLES ${CMAKE_CURRENT_SOURCE_DIR}/../examples/lvgl/get_started)
add_executable(examples_get_started examples_get_started.cpp
  ${CPPREFLECTUI_EXAMPLES}/hello_world.cpp ${CPPREFLECTUI_EXAMPLES}/slider.cpp
  ${CPPREFLECTUI_EXAMPLES}/styles.cpp ${CPPREFLECTUI_EXAMPLES}/button.cpp)
target_compile_options(examples_get_started PRIVATE --embed-dir=${CPPREFLECTUI_EXAMPLES})
target_link_libraries(examples_get_started PRIVATE
  cppreflectui::cppreflectui cppreflectui_warnings mp-units::mp-units lvgl_c_get_started)
add_test(NAME examples_get_started COMMAND examples_get_started)

# LVGL's examples/widgets, one test per widget folder. The arguments after the
# folder are the ported examples: lv_example_<folder>_<name>.c is compared with
# examples/lvgl/widgets/<folder>_<name>.cpp. ASSETS names the pictures they use.
set(CPPREFLECTUI_C_WIDGETS ${lvgl_SOURCE_DIR}/examples/widgets)
set(CPPREFLECTUI_WIDGETS ${CMAKE_CURRENT_SOURCE_DIR}/../examples/lvgl/widgets)
function(cppreflectui_widget_ports folder)
  cmake_parse_arguments(arg "" "" "ASSETS" ${ARGN})
  set(originals)
  set(ports)
  foreach(name ${arg_UNPARSED_ARGUMENTS})
    # A port follows the release. Where the v10 pin has an older form of an example, the release's file is
    # compared there too, from a copy.
    set(released ${CMAKE_CURRENT_SOURCE_DIR}/lvgl_v9_6_1/lv_example_${folder}_${name}.c)
    if(EXISTS ${released} AND NOT CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
      list(APPEND originals ${released})
    else()
      list(APPEND originals ${CPPREFLECTUI_C_WIDGETS}/${folder}/lv_example_${folder}_${name}.c)
    endif()
    list(APPEND ports ${CPPREFLECTUI_WIDGETS}/${folder}_${name}.cpp)
  endforeach()
  # The pictures an example draws with come from LVGL's examples/assets.
  foreach(asset ${arg_ASSETS})
    list(APPEND originals ${lvgl_SOURCE_DIR}/examples/assets/${asset}.c)
  endforeach()
  add_library(lvgl_c_widgets_${folder} STATIC EXCLUDE_FROM_ALL ${originals})
  target_link_libraries(lvgl_c_widgets_${folder} PRIVATE lvgl::lvgl)
  target_compile_definitions(lvgl_c_widgets_${folder} PRIVATE LV_BUILD_EXAMPLES=1)
  # An original includes "../../lv_examples.h"; a copy of one finds it from here.
  target_include_directories(lvgl_c_widgets_${folder} PRIVATE ${CPPREFLECTUI_C_WIDGETS}/${folder})

  add_executable(examples_widgets_${folder} examples_widgets_${folder}.cpp ${ports})
  target_compile_options(examples_widgets_${folder} PRIVATE --embed-dir=${CPPREFLECTUI_WIDGETS})
  target_link_libraries(examples_widgets_${folder} PRIVATE
    cppreflectui::cppreflectui cppreflectui_warnings mp-units::mp-units lvgl_c_widgets_${folder})
  add_test(NAME examples_widgets_${folder} COMMAND examples_widgets_${folder})
endfunction()

cppreflectui_widget_ports(label bind_text long_mode recolor set_text_newline styling text_align)
cppreflectui_widget_ports(button basic event states styling)
cppreflectui_widget_ports(arc bind_value change_rate event img_indicator mode pie_chart rotation
                    set_angles styling value_range
                    ASSETS img_arc_bg img_arc_indicator)
cppreflectui_widget_ports(bar bind_value img_indicator modes orientation styling value_range
                    ASSETS img_bar_bg img_bar_indicator)
cppreflectui_widget_ports(slider bind_state bind_value event img_indicator modes reversed_direction
                    styling value_range_orientation
                    ASSETS img_bar_bg img_bar_indicator)
cppreflectui_widget_ports(switch event orientation state styling)
cppreflectui_widget_ports(checkbox bind_checked event states styling text)
cppreflectui_widget_ports(led brightness color styling)
cppreflectui_widget_ports(line points)
cppreflectui_widget_ports(obj bind_style)
cppreflectui_widget_ports(buttonmatrix event map one_checked popover recolor styling)
cppreflectui_widget_ports(dropdown bind_value direction event text)
# LVGL draws a roller with a left shift of a negative number (lv_roller.c, draw_main), which a
# sanitizer stops on. The picture is compared in the builds that have none.
if(NOT CPPREFLECTUI_SANITIZE)
  cppreflectui_widget_ports(roller bind_value event options styling visible_rows
                      ASSETS font_example_large)
endif()
cppreflectui_widget_ports(spinbox bind_value format rollover styling value)
cppreflectui_widget_ports(spinner basic)
cppreflectui_widget_ports(textarea cursor placeholder)
cppreflectui_widget_ports(image inner_align src transformations ASSETS img_example_lvgl_logo)
cppreflectui_widget_ports(scale modes range styling ticks)
cppreflectui_widget_ports(keyboard modes popovers textarea)

add_executable(font font.cpp)
target_compile_options(font PRIVATE --embed-dir=${lvgl_SOURCE_DIR})  # two of LVGL's own font files
target_link_libraries(font PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME font COMMAND font A:${CMAKE_CURRENT_SOURCE_DIR}/ref/font.png)
# Characters beyond the default set, and a picture of the euro sign and the middle dot.
add_executable(font_extra font_extra.cpp)
target_link_libraries(font_extra PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME font_extra COMMAND font_extra A:${CMAKE_CURRENT_SOURCE_DIR}/ref/font_extra.png)
# The fonts are the bytes that one evaluation of the whole font made.
add_executable(font_bytes font_bytes.cpp)
target_compile_options(font_bytes PRIVATE --embed-dir=${lvgl_SOURCE_DIR})
target_link_libraries(font_bytes PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME font_bytes COMMAND font_bytes)

add_executable(image image.cpp)
target_link_libraries(image PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME image COMMAND image A:${CMAKE_CURRENT_SOURCE_DIR}/ref/image.png)
cppreflectui_test(image_alone)
cppreflectui_test(pixels)
# A place outside a picture, on each side of each direction, ends the program. The sides are 16.
foreach(place put:-1:0 put:16:0 put:17:0 put:0:-1 put:0:16 put:0:17 row:0:-1 row:0:16 row:0:17)
  string(REPLACE ":" ";" arguments "${place}")
  list(GET arguments 0 call)
  list(GET arguments 1 x)
  list(GET arguments 2 y)
  add_test(NAME pixels_violation_${call}_${x}_${y}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:pixels> "-DCASE=${call};${x};${y}"
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(color_rule)
target_link_libraries(color_rule PRIVATE cppreflectui_test_data)
# A row of a picture and a line of its file that differ in length end the program, and so does a null rule.
# The sizes are bytes: a pixel of the row has four, or two, and one of the line one, three or four.
foreach(sizes null:0:0 indexed:8:5 indexed:8:1 indexed:9:2 indexed:9:4 rgb:8:7 rgb:8:3 rgba:8:12 rgba:8:4)
  string(REPLACE ":" ";" arguments "${sizes}")
  string(REPLACE ":" "_" case "${sizes}")
  add_test(NAME color_rule_violation_${case}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:color_rule> "-DCASE=${arguments}"
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(painted)
# A column outside the line being painted ends the program.
foreach(column before after further)
  add_test(NAME painted_violation_${column}
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:painted> -DCASE=${column}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_violation.cmake)
endforeach()
cppreflectui_test(collage)
# The same collage with a data cache so small that a turned collage is copied in strips.
add_executable(collage_cache collage.cpp)
target_link_libraries(collage_cache PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
cppreflectui_settings(collage_cache settings/collage_cache.json)
add_test(NAME collage_cache COMMAND collage_cache)
# A picture made by the compiler is named by its file, not by its pixels: a name of a million characters
# stops Apple's linker (tools/check_symbols.py). The object file of a large picture in the 32-bit form
# is read by the test image_symbols.
add_library(image_symbols OBJECT image_symbols.cpp)
target_link_libraries(image_symbols PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
# A page keeps no address of its tree, so an optimised build does not store the tree (the test page_symbols).
add_library(page_symbols OBJECT page_symbols.cpp)
target_link_libraries(page_symbols PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
# As a device builds it: without optimisation the compiler stores every constant that code reads.
target_compile_options(page_symbols PRIVATE -Os)
# A text token is no view into its token file, so a stored struct of tokens does not keep the file (the test
# token_symbols).
add_library(token_symbols OBJECT token_symbols.cpp)
target_link_libraries(token_symbols PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
target_compile_options(token_symbols PRIVATE -Os)
add_executable(encoded_image encoded_image.cpp)
target_link_libraries(encoded_image PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
add_test(NAME encoded_image COMMAND encoded_image A:${CMAKE_CURRENT_SOURCE_DIR}/ref/encoded_image.png)
target_link_libraries(image_alone PRIVATE cppreflectui_test_data)
# A photo of 144 x 144 pixels decodes within GCC's default operation limit, also under the sanitizers.
cppreflectui_test(image_144)
target_link_libraries(image_144 PRIVATE cppreflectui_test_data)
cppreflectui_settings(image_144 settings/image_144.json)

add_executable(styles styles.cpp)
target_link_libraries(styles PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME styles COMMAND styles A:${CMAKE_CURRENT_SOURCE_DIR}/ref/styled.png)

# The printer panel of examples/ports/slint/printer: each page, compared with a reference picture.
add_executable(ports_printer ports_printer.cpp)
target_link_libraries(ports_printer PRIVATE printer_pages cppreflectui_warnings)
add_test(NAME ports_printer COMMAND ports_printer A:${CMAKE_CURRENT_SOURCE_DIR}/ref/printer_)
# With page memory, every screen of the watch fits the block the compiler gave its page.
if(CPPREFLECTUI_PAGE_MEMORY)
  add_executable(watch_page_memory watch_page_memory.cpp)
  target_link_libraries(watch_page_memory PRIVATE watch_pages cppreflectui_warnings)
  add_test(NAME watch_page_memory COMMAND watch_page_memory)
endif()
# What the port costs in heap and in widgets made and deleted while the queue changes.
add_executable(printer_cost printer_cost.cpp)
target_link_libraries(printer_cost PRIVATE printer_pages cppreflectui_warnings)
add_test(NAME printer_cost COMMAND printer_cost)
# The print queue of that port, built with crui::each, against the way the port builds it.
add_executable(lists_printer lists_printer.cpp)
target_link_libraries(lists_printer PRIVATE printer_pages cppreflectui_warnings)
add_test(NAME lists_printer COMMAND lists_printer)

# The pictures of docs/port-slint-printer.md are the ones the port's screenshot tool writes.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/ports_printer_out)
add_test(NAME ports_printer_shot COMMAND printer_shot ${CMAKE_CURRENT_BINARY_DIR}/ports_printer_out)
set_tests_properties(ports_printer_shot PROPERTIES FIXTURES_SETUP ports_printer_pictures)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  foreach(scene home copy)
    add_test(NAME ports_printer_picture_${scene}
             COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/ports_printer_out/${scene}.png
                     ${PROJECT_SOURCE_DIR}/docs/media/printer-${scene}.png)
    set_tests_properties(ports_printer_picture_${scene} PROPERTIES FIXTURES_REQUIRED ports_printer_pictures)
  endforeach()
endif()

# The treadmill panel of examples/ports/qt/treadmill: each scene, compared with a reference picture.
add_executable(ports_treadmill ports_treadmill.cpp)
target_link_libraries(ports_treadmill PRIVATE treadmill_pages cppreflectui_warnings)
add_test(NAME ports_treadmill COMMAND ports_treadmill ${CMAKE_CURRENT_SOURCE_DIR}/ref/treadmill_)

# The rule that every text can be read (crui/detail/contrast.hpp, docs/contrast.md): each message, and each reason for one.
cppreflectui_compile_fail_message(contrast_beside static_assert "crui: the compiler cannot tell whether the label 'Berlin' can be read: another widget of the same parent may lie under it. Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<\"the user picks the photo\">.")
cppreflectui_compile_fail_message(contrast_bound_ground static_assert "crui: the compiler cannot tell whether the label 'Save' can be read: the colour under it follows a state. Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<\"the user picks the photo\">.")
cppreflectui_compile_fail_message(contrast_bound_text static_assert "crui: the compiler cannot tell whether the label 'Save' can be read: its text colour follows a state. Give the text a constant colour, or a look that follows the mode (crui::mode_look). If it must stay so, say why: .style = ... | crui::contrast_unchecked<\"red and green are both light\">.")
cppreflectui_compile_fail_message(contrast_faded static_assert "crui: the compiler cannot tell whether the label 'Save' can be read: a layer or a state fades it (.opa_layered, .opa). Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<\"the user picks the photo\">.")
cppreflectui_compile_fail_message(contrast_gradient static_assert "crui: the compiler cannot tell whether the label 'Berlin' can be read: a gradient of several colours lies under it. Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<\"the user picks the photo\">.")
cppreflectui_compile_fail_message(contrast_low static_assert "crui: the label 'Save' cannot be read: #888888 on #ffffff is a contrast of 3.5, and text needs 4.5 (WCAG 2.2). Give the label another text_color or bg_color.")
cppreflectui_compile_fail_message(contrast_low_between_two static_assert "crui: the label 'Sunset' cannot be read: #ffffff on #202020 to #808080 is a contrast of 3.9, and text needs 4.5 (WCAG 2.2). Give the label another text_color or bg_color.")
cppreflectui_compile_fail_message(contrast_low_icon static_assert "crui: the label that shows an icon cannot be read: #bbbbbb on #f5f5f5 is a contrast of 1.7, and an icon needs 3 (WCAG 2.2). Give the label another text_color or bg_color.")
cppreflectui_compile_fail_message(contrast_low_in_a_theme static_assert "crui: the label 'Save' cannot be read in the theme crui::signal::day: #dddddd on #ffffff is a contrast of 1.3, and text needs 4.5 (WCAG 2.2). Give the label another text_color or bg_color.")
cppreflectui_compile_fail_message(contrast_low_placeholder static_assert "crui: the placeholder of the textarea (its part custom_first) cannot be read: #bdbdbd on #ffffff is a contrast of 1.8, and text needs 4.5 (WCAG 2.2). Give the placeholder of the textarea (its part custom_first) another text_color or bg_color.")
cppreflectui_compile_fail_message(contrast_low_pressed static_assert "crui: the label 'Save' cannot be read while the button is pressed: #dcdcdc on #888888 is a contrast of 2.5, and text needs 4.5 (WCAG 2.2). Give the button another text_color or bg_color for the state pressed.")
cppreflectui_compile_fail_message(contrast_many_states constexpr "crui: the compiler checks whether a text can be read in at most seven states of a widget, and its styles name more. Name fewer states, or say why it need not be checked: crui::contrast_unchecked<\"...\">.")
cppreflectui_compile_fail_message(contrast_no_reason static_assert "crui: say why the text need not be checked: crui::contrast_unchecked<\"the user picks the photo\">.")
cppreflectui_compile_fail_message(contrast_page static_assert "crui: a page of another file is checked in its own file, on the ground and with the text colour of the screen (#f5f5f5), and this crui::shown stands on something else. Leave the ground, the text colour and the opacity of the widgets around it as they are, and give each page its own. If each page draws its own ground, say so: .style = ... | crui::contrast_unchecked<\"each page draws its ground\">.")
cppreflectui_compile_fail_message(contrast_picture static_assert "crui: the compiler cannot tell whether the label 'Berlin' can be read: a picture may lie under it. Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<\"the user picks the photo\">.")
cppreflectui_compile_fail_message(contrast_recolor static_assert "crui: the compiler cannot tell whether the label 'a #ff0000 red# word' can be read: the text names colours of its own (.recolor). Give the text a constant colour, or a look that follows the mode (crui::mode_look). If it must stay so, say why: .style = ... | crui::contrast_unchecked<\"red and green are both light\">.")
cppreflectui_compile_fail_message(contrast_statement_in_on constexpr "crui: crui::text_ground and crui::contrast_unchecked say what the text of a widget lies on. Alone, a crui::on of one state of the widget may hold a text_ground: crui::on(\"alt\", crui::text_ground(tok.color.night)). Otherwise put them beside crui::on, not in it: base | crui::on(\"pressed\", {...}) | crui::text_ground(tok.color.scrim).")
cppreflectui_compile_fail_message(contrast_statement_in_theme constexpr "crui: a theme cannot say what the text of every widget of a kind lies on. Put crui::text_ground or crui::contrast_unchecked in the .style of the widget that holds the text.")
cppreflectui_compile_fail_message(contrast_indicator static_assert "crui: the compiler cannot tell whether the label 'Volume' can be read: the indicator of a slider, a bar or a switch moves under it. Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<\"the user picks the photo\">.")
cppreflectui_compile_fail_message(contrast_tinted static_assert "crui: the compiler cannot tell whether the label 'Save' can be read: LVGL changes its colours when it is drawn (.recolor_opa, .color_filter_dsc, .blend_mode). Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: crui::contrast_unchecked<\"the user picks the photo\">.")
# The rule that a finger can hit what it presses (crui/detail/touch_size.hpp, docs/touch-size.md): each message, and each reason for one.
cppreflectui_compile_fail_message(touch_content static_assert "crui: the compiler cannot tell whether the button 'Save' is large enough for a finger: its width and its height depend on what it holds. What a finger presses is at least 48 by 48 px (crui::touch_target). Say its size, .size = {96 * crui::px, 48 * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_grown static_assert "crui: the compiler cannot tell whether the button 'Save' is large enough for a finger: its width is what a row or a column has left (.flex_grow). What a finger presses is at least 48 by 48 px (crui::touch_target). Say its size, .size = {96 * crui::px, 48 * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_handler static_assert "crui: the obj 'key' is too small for a finger: its width is 30 px and its height is 36 px. What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger press around it: .ext_click_area = 9. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_limited static_assert "crui: the compiler cannot tell whether the button 'Save' is large enough for a finger: its width has a limit that is not known (.max_width, .max_height). What a finger presses is at least 48 by 48 px (crui::touch_target). Say its size, .size = {96 * crui::px, 48 * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_low static_assert "crui: the button 'Save' is too small for a finger: its height is 40 px. What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger press around it: .ext_click_area = 4. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_parent static_assert "crui: the compiler cannot tell whether the button 'Save' is large enough for a finger: its width is a part of its parent's. What a finger presses is at least 48 by 48 px (crui::touch_target). Say its size, .size = {96 * crui::px, 48 * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_reach static_assert "crui: the slider 'volume' is too small for a finger: its height is 13 px, with 7 px around it that take the finger too. What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger press around it: .ext_click_area = 18. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_screen static_assert "crui: the compiler cannot tell whether the button 'Save' is large enough for a finger: its width is a part of the screen's. What a finger presses is at least 48 by 48 px (crui::touch_target). Say its size, .size = {96 * crui::px, 48 * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_state static_assert "crui: the compiler cannot tell whether the button 'Save' is large enough for a finger: its width follows a state. What a finger presses is at least 48 by 48 px (crui::touch_target). Say its size, .size = {96 * crui::px, 48 * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_no_reason static_assert "crui: say why the widget may be small for a finger: crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_statement_in_on constexpr "crui: crui::touch_unchecked says that a widget is small on purpose, in all its states. Put it beside crui::on, not in it: base | crui::on(\"pressed\", {...}) | crui::touch_unchecked<\"sixteen keys share a small face\">.")
cppreflectui_compile_fail_message(touch_statement_in_theme constexpr "crui: a theme cannot say why every widget of a kind may be small for a finger. Put crui::touch_unchecked in the .style of the widget.")
cppreflectui_compile_fail_message(touch_target_no_pixels constexpr "crui: crui::touch_target is a number of pixels, the least width and height of what a finger presses: template <> inline constexpr auto crui::touch_target<crui::override> = tok.size.target;")

# The rule that a font can draw every character of a fixed text (crui/detail/glyphs.hpp, docs/glyphs.md): each message.
cppreflectui_compile_fail_message(glyphs_missing static_assert "crui: the label 'Piątek' cannot be drawn whole: LVGL's own font Montserrat has no 'ą' (U+0105). Give the text a font of your own that has it: .style = {.text_font = ...} (docs/fonts.md).")
cppreflectui_compile_fail_message(glyphs_named static_assert "crui: the label 'Piątek 5 €' cannot be drawn whole: the font text.title has no 'ą' (U+0105). Add it to the typography token text.title: \"$extensions\": {\"io.github.cppreflectui\": {\"extra_characters\": \"\\u0105\"}}.")
cppreflectui_compile_fail_message(glyphs_named_exact static_assert "crui: the label '12:30 am' cannot be drawn whole: the font text.title has no ' ' (U+0020), 'a' (U+0061), 'm' (U+006D). Add them to the typography token text.title: \"$extensions\": {\"io.github.cppreflectui\": {\"characters\": \"... am\"}}.")
cppreflectui_compile_fail_message(glyphs_icon static_assert "crui: the label that shows an icon cannot be drawn whole: the font text.title has no (U+E32A). Add it to the typography token text.title: \"$extensions\": {\"io.github.cppreflectui\": {\"icons\": \"...\", with the names of the icons}}.")
cppreflectui_compile_fail_message(glyphs_icon_no_font static_assert "crui: the label that shows an icon cannot be drawn whole: LVGL's own font Montserrat has no (U+E270). Draw the icons in a font of your own and name it: .style = {.text_font = ...} (docs/icons.md).")
cppreflectui_compile_fail_message(glyphs_drawn static_assert "crui: the label '21%' cannot be drawn whole: its font has no '%' (U+0025). Draw the font with it: crui::ascii_plus<\"%\"> as the characters of its crui::typeface or crui::font.")
cppreflectui_compile_fail_message(glyphs_file static_assert "crui: the compiler cannot tell whether the label 'Save' can be drawn whole: its font is defined in another file, and no typography token names it. Say which characters the font holds: .style = ... | crui::font_holds(\"0123456789\"). If nothing can be said, say why: crui::glyphs_unchecked<\"the file holds every letter of Europe\">.")
cppreflectui_compile_fail_message(glyphs_device static_assert "crui: the compiler cannot tell whether the label 'Save' can be drawn whole: its font is drawn while the program runs, or follows a state. Say which characters the font holds: .style = ... | crui::font_holds(\"0123456789\"). If nothing can be said, say why: crui::glyphs_unchecked<\"the file holds every letter of Europe\">.")
cppreflectui_compile_fail_message(glyphs_stated static_assert "crui: the label '21%' cannot be drawn whole: its font (crui::font_holds) has no '%' (U+0025). Name it in crui::font_holds if the font has it.")
cppreflectui_compile_fail_message(glyphs_needs_icons static_assert "crui: the compiler cannot tell whether the label 'a' can be drawn whole: the token of its font text.title names icons, and this file does not include <crui/icons.hpp>. Include it.")
cppreflectui_compile_fail_message(glyphs_draw_needs_icons constexpr "crui: a typography token names the icons that its font holds, and the names are in <crui/icons.hpp>: add #include <crui/icons.hpp>")
cppreflectui_compile_fail_message(glyphs_list static_assert "crui: the dropdown 'mało\\ndużo' cannot be drawn whole in the list that it opens: LVGL's own font Montserrat has no 'ł' (U+0142), 'ż' (U+017C). The list is a widget of its own, in the font of the screen. Give it another in the theme: .dropdownlist = {.style = {.text_font = ...}} (docs/themes.md).")
cppreflectui_compile_fail_message(glyphs_page static_assert "crui: a page of another file is checked in its own file, with the font of the screen, and this crui::shown stands in another font. Leave the .text_font of the widgets around it as it is, and give each page its own. If each page names its fonts, say so: .style = ... | crui::glyphs_unchecked<\"each page names its fonts\">.")
cppreflectui_compile_fail_message(glyphs_no_reason static_assert "crui: say why the characters need not be checked: crui::glyphs_unchecked<\"the file holds every letter of Europe\">.")
cppreflectui_compile_fail_message(glyphs_holds_nothing constexpr "crui: crui::font_holds names the characters that a font holds: crui::font_holds(\"0123456789:\").")
cppreflectui_compile_fail_message(glyphs_statement_in_on constexpr "crui: crui::font_holds and crui::glyphs_unchecked speak of the font of a widget, in all its states. Put them beside crui::on, not in it: base | crui::on(\"pressed\", {...}) | crui::font_holds(\"0123456789\").")
cppreflectui_compile_fail_message(glyphs_statement_in_theme constexpr "crui: a theme cannot say what the font of every widget of a kind holds. Put crui::font_holds or crui::glyphs_unchecked in the .style of the widget that shows the text.")
cppreflectui_compile_fail_message(glyphs_typeface constexpr "crui: only this file knows which characters the font 'text.title' holds, and the files that name it are checked for characters it cannot draw. Say them on the typography token, not in the typeface: \"$extensions\": {\"io.github.cppreflectui\": {\"characters\": \"0123456789:\"}}, or \"extra_characters\": \"\\u20ac\" on top of the space to the tilde, or \"icons\": \"gear check\".")
cppreflectui_compile_fail_message(glyphs_typeface_other constexpr "crui: only this file knows which characters the font 'text.title' holds, and the files that name it are checked for characters it cannot draw. Say them on the typography token, not in the typeface: \"$extensions\": {\"io.github.cppreflectui\": {\"characters\": \"0123456789:\"}}, or \"extra_characters\": \"\\u20ac\" on top of the space to the tilde, or \"icons\": \"gear check\".")
cppreflectui_compile_fail_message(tokens_font_key constexpr "crui: design tokens: 'text.title': a typography token has no 'glyphs' in $extensions 'io.github.cppreflectui'. It says which characters the font holds: \"characters\", \"extra_characters\" or \"icons\".")
cppreflectui_compile_fail_message(glyphs_many_fonts constexpr "crui: the compiler checks the characters of a text in at most twelve fonts that the states of a widget name. Name fewer.")
cppreflectui_compile_fail_message(font_token_not_utf8 constexpr "crui: the characters of a typography token are not UTF-8 text.")
cppreflectui_compile_fail_message(tokens_font_not_text constexpr "crui: design tokens: 'text.title': 'characters' of the font is not a string.")
cppreflectui_compile_fail_message(dump_not_a_sink deleted "dump takes a sink: something to call with a std::string_view, for example [&](std::string_view piece) { text += piece; }")
cppreflectui_compile_fail(dump_loaded_not_a_sink "dump takes a sink: something to call with a std::string_view")
cppreflectui_compile_fail_message(unknown_property constexpr "crui: widget 'label' has no property 'txt' to set. Its own: <<names>>. Every 'lv_obj_set_*' property of obj works too.")
cppreflectui_compile_fail_message(unknown_widget constexpr "crui: there is no widget 'lable'. Valid: <<widgets>>.")
cppreflectui_compile_fail(big_capture "an event handler may capture nothing, or one pointer-sized")
# A part that constrains its parameters with the public concepts (docs/concepts.md).
# The whole message of a handler that holds state, sentence by sentence: each says what to do.
string(CONCAT handler_state_message "It takes a function or a lambda that captures nothing: `&function`, `\\[\\] \\{ \\.\\.\\. \\}` or "
    "`\\[\\]\\(crui::event e\\) \\{ \\.\\.\\. \\}`, or for on_swiped `\\[\\]\\(crui::swipe d\\) \\{ \\.\\.\\. \\}`\\. A handler in a constexpr tree is a plain function pointer, "
    "so it cannot hold state: name the state as a template argument "
    "\\(`template <crui::dependency auto& Count>`\\) and use it in the lambda, or add the handler to "
    "the view with on<LV_EVENT_\\.\\.\\.>\\(\\)\\.")
cppreflectui_compile_fail(handler_capturing_lambda "${handler_state_message}")
cppreflectui_compile_fail(part_handler_capturing_lambda "without_captures__name_the_state_as_a_template_argument")
cppreflectui_compile_fail(part_event_handler_capturing_lambda "${handler_state_message}")
cppreflectui_compile_fail(part_tree_handler_not_callable "requires +tree_handler<")
cppreflectui_compile_fail(part_handler_not_callable "requires +event_handler<")
cppreflectui_compile_fail(part_dependency_plain_value "requires +dependency<")
cppreflectui_compile_fail(part_dependency_template_argument "crui::dependency<")
cppreflectui_compile_fail(part_dependency_requires_clause "dependency<")
cppreflectui_compile_fail(part_font_not_a_font "requires +font_value<")
cppreflectui_compile_fail(part_token_wrong_value "token_of<")
cppreflectui_compile_fail(part_tree_node_not_a_node "requires +tree_node<")
cppreflectui_compile_fail(part_style_not_a_style "requires +style_value<")
cppreflectui_compile_fail(unknown_id "the tree has no id 'titel'. Its ids: title")
cppreflectui_compile_fail(duplicate_id "the id 'a' is used twice in one tree")
cppreflectui_compile_fail_message(list_without_rows static_assert "crui: a list holds at least one row: crui::list<track, 8>.")
cppreflectui_compile_fail_message(each_two_rows static_assert "crui: crui::each takes one row template. Put several widgets in one: crui::each(tracks, &track::id, crui::row(a, b)).")
cppreflectui_compile_fail_message(each_row_storage static_assert "crui: a row of crui::each cannot hold a node that keeps run-time storage yet: crui::each builds its rows outside the tree's storage. Put that node outside the row template.")
cppreflectui_compile_fail(mounted_detach_storage "keeps run-time storage inside its crui::mounted, so its widgets cannot")
cppreflectui_compile_fail(place_storage "crui::place leaves the widgets to their parent, and this tree keeps run-time")
cppreflectui_compile_fail(one_of_unknown_tree "other is not a tree of this crui::one_of. Its trees: home, settings.")
cppreflectui_compile_fail_message(visit_no_arm_for_tree constexpr "crui: no arm of visit takes the tree settings. Add an arm that takes crui::held<settings>, or one that takes auto.")
cppreflectui_compile_fail(visit_arm_never_called "arm 2 of visit can never be called.*The slot's trees: home, settings.")
cppreflectui_compile_fail_message(visit_arm_takes_mounted constexpr "crui: an arm of visit takes crui::held<home>, not crui::mounted<home>: write [](crui::held<home> page). The handle checks that the slot still holds home each time it is used.")
cppreflectui_compile_fail_message(visit_arm_takes_tree_by_value constexpr "crui: an arm of visit takes crui::held<home>, not crui::mounted<home>: write [](crui::held<home> page). The handle checks that the slot still holds home each time it is used.")
cppreflectui_compile_fail_message(visit_arm_auto_reference constexpr "crui: arm 2 of visit cannot take crui::held<settings>. Take the handle by value: [](auto page), or [](crui::held<settings> page).")
cppreflectui_compile_fail(visit_named_no_conversion "arm 2 of visit returns std::basic_string_view<char>, which does not convert to int, the result that visit<R> names")
cppreflectui_compile_fail(visit_tree_twice "arm 2 of visit can never be called.*each tree once")
cppreflectui_compile_fail_message(visit_no_common_type constexpr "crui: the arms of visit return types with no common type: int and const char*. Make the arms return types that convert to one type, as std::visit needs.")
cppreflectui_compile_fail(one_of_tree_twice "the tree home is listed twice in this crui::one_of")
cppreflectui_compile_fail(loop_not_a_source "a source of the application's loop has a member function poll\\(\\)")
cppreflectui_compile_fail(loop_temporary_application "a source joins an application that outlives it: declare the application first, then the source")
cppreflectui_compile_fail(pointer_polled_press "this pointer is polled: LVGL asks its function. Use crui::pointer mouse\\{display\\} to feed one")
cppreflectui_compile_fail(pointer_polled_move "this pointer is polled: LVGL asks its function. Use crui::pointer mouse\\{display\\} to feed one")
cppreflectui_compile_fail(pointer_polled_release "this pointer is polled: LVGL asks its function. Use crui::pointer mouse\\{display\\} to feed one")
cppreflectui_compile_fail(pointer_feeder_without_detach "a polled pointer takes a function crui::pointer_sample\\(\\): LVGL calls it at each read")
cppreflectui_compile_fail(pointer_feeder_without_attach "a polled pointer takes a function crui::pointer_sample\\(\\): LVGL calls it at each read")
cppreflectui_compile_fail(pointer_polled_feed "this pointer is polled: LVGL asks its function. Use crui::pointer mouse\\{display\\} to feed one")
cppreflectui_compile_fail(pointer_polled_temporary_display "the pointer keeps a pointer to its display: declare the display first, then the pointer")
cppreflectui_compile_fail(pointer_temporary_display "the pointer keeps a pointer to its display: declare the display first, then the pointer")
cppreflectui_compile_fail(pointer_capturing_lambda "a polled pointer takes a function crui::pointer_sample\\(\\): LVGL calls it at each read. A lambda that captures is not one\\; keep its state in a global or a static")
cppreflectui_compile_fail(pointer_queue_too_large "Capacity <= .*most_pointer_samples")
cppreflectui_compile_fail(storage_kind_shape "a node kind with a member `storage` declares it as")
cppreflectui_compile_fail_message(each_without_row static_assert "crui: crui::each needs a row template: crui::each(tracks, &track::id, crui::label(...)).")
cppreflectui_compile_fail_message(each_plain_key static_assert "crui: a key names one row, and is compared as a state compares its value. Give it a named type, `struct track_id { int value; };`, or an enum. To allow plain integers, set rules.raw_integer_state in the settings.")
cppreflectui_compile_fail_message(each_not_a_list deleted "crui: crui::each takes a crui::list and the member of its rows that holds the key: crui::each(tracks, &track::id, track_row).")
cppreflectui_compile_fail(each_key_of_another_row "crui::each takes a crui::list and the member of its rows that holds the key")
cppreflectui_compile_fail_message(each_twice_in_one_widget static_assert "crui: a widget holds at most one crui::each. Put each one in a widget of its own: crui::column(crui::each(a, &row::id, row)), crui::column(crui::each(b, &row::id, row)).")
cppreflectui_compile_fail_message(row_field_outside_each static_assert "crui: crui::bind(&T::field) follows a field of a row, and this node is not in a row. Use it in the row template of crui::each: crui::each(tracks, &track::id, crui::label({.text = crui::bind(&track::title)})).")
cppreflectui_compile_fail_message(row_field_plain_int static_assert "crui: a field of a plain integer does not say what the number is. If it is a measure, give it a unit with mp-units. If it counts things, use crui::counter. For anything else, name it: `struct pages { int value; };`. To allow plain integers, set rules.raw_integer_state in the settings.")
cppreflectui_compile_fail_message(row_field_string_view static_assert "crui: a std::string_view field has no ending zero, which LVGL needs. Make the field a const char*, a std::string or a char array.")
cppreflectui_compile_fail(row_field_not_a_value "a field of a row follows like a state")
cppreflectui_compile_fail_message(row_field_function deleted "crui: crui::bind(&T::member) follows a data member of a row. A member function has no value to show: keep the value in a field of the row.")
cppreflectui_compile_fail_message(row_field_wrong_property static_assert "crui: this property takes a whole number (not bool, not floating point), then true or false, and the state holds const char*. A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.")
cppreflectui_compile_fail(row_field_two_values "takes more than one value and cannot follow a field of a row")
cppreflectui_compile_fail_message(row_view_unknown_id constexpr "crui: the row template has no id 'titel'. Its ids: title.")
cppreflectui_compile_fail_message(row_template_duplicate_id constexpr "crui: the id 'a' is used twice in one row template. Ids must be unique.")
cppreflectui_compile_fail(part_repeat_capturing_lambda "a_part_captures_nothing__name_what_it_needs_as_a_template_argument")
cppreflectui_compile_fail_message(for_each_unknown_but static_assert "crui: crui::but names a value that is no enumerator of the enum. Name enumerators of the enum given to crui::for_each: crui::for_each<subpage, crui::but<subpage::none>>.")
cppreflectui_compile_fail_message(for_each_part_rejects static_assert "crui: the part of crui::for_each does not accept this element as a template argument. Write it as a generic lambda that takes it: []<subpage Page> { ... } for an enumerator, []<crui::field F> { ... } for a member, []<record R> { ... } for a record.")
cppreflectui_compile_fail_message(for_each_id_in_part constexpr "crui: a part of crui::for_each sets the id 'tile', and a repetition would use it more than once. Leave the id out: the repeated widgets are not reached by id. For rows that change at run time use crui::each.")
cppreflectui_compile_fail_message(for_each_nothing_left constexpr "crui: crui::for_each<subpage> has no enumerator left to repeat. Every enumerator is left out by crui::but, or the enum has none.")
cppreflectui_compile_fail_message(for_each_not_an_enum static_assert "crui: crui::for_each<E> takes an enum, one part for each of its enumerators. For a constant array write crui::for_each<items>(part), for the members of a struct crui::for_each_field<T>(part).")
cppreflectui_compile_fail_message(for_each_part_not_a_widget static_assert "crui: the part of crui::for_each returns a widget: crui::button({...}, child), crui::row(child), crui::label({...}). It returned something else.")
cppreflectui_compile_fail_message(for_each_field_without_caption constexpr "crui: crui::for_each_field<plain> finds no member with a caption, and a member without one is not repeated. Mark the members to show: [[=crui::caption{\"queue.owner\"}]] const char* owner;")
cppreflectui_compile_fail_message(for_each_empty_array static_assert "crui: crui::for_each<items> has no record to repeat: the array is empty.")
cppreflectui_compile_fail(caption_not_a_literal "a caption is a string literal")
cppreflectui_compile_fail(like_missing_member "finds no member named 'scan'")
cppreflectui_compile_fail_message(each_selected_wrong_type static_assert "crui: .selected follows the key of the selected row. Bind a state of the key's type: `constinit crui::state<track_id> current{};`, then .selected = crui::bind(current).")
cppreflectui_compile_fail_message(each_selected_and_checked static_assert "crui: .selected gives the selected row the checked state, and this row template sets .checked itself. Keep one of them.")
cppreflectui_compile_fail(props_without_braces "made_with_braces")
# The guard of include_only fails on an eager scan of the global namespace.
cppreflectui_compile_fail(eager_scan "evaluation operation count exceeds limit of ${cppreflectui_include_only_ops}")
target_compile_options(fail_eager_scan PRIVATE -fconstexpr-ops-limit=${cppreflectui_include_only_ops})
cppreflectui_compile_fail_message(set_inline_style deleted "crui: a style in set() is made with crui::style({...}): view.set({.style = crui::style({.radius = ...})}).")
cppreflectui_compile_fail_message(set_named_props deleted "crui: pass the properties in place: view.set({...}). A prepared set of properties is a function that calls set().")
cppreflectui_compile_fail_message(set_named_set_props deleted "crui: pass the properties in place: view.set({...}). A prepared set of properties is a function that calls set().")
cppreflectui_compile_fail_message(set_constexpr_props deleted "crui: pass the properties in place: view.set({...}). A prepared set of properties is a function that calls set().")
cppreflectui_compile_fail(props_unknown_name "no match for call to .*factory<crui::detail::fixed<4>.\"arc\"")
cppreflectui_compile_fail_message(props_needs_unit static_assert "crui: wrong value for this property. It takes a width or x (120 * crui::px, 50 * crui::pct or crui::size_content, not a vertical length). You gave int.")
cppreflectui_compile_fail_message(props_wrong_unit static_assert "crui: wrong value for this property. It takes an angle in whole degrees (90 * crui::deg). You gave crui::length.")
cppreflectui_compile_fail(props_wrong_order "designator order for field .*::id. does not match declaration order")
cppreflectui_compile_fail_message(props_bool_as_int static_assert "crui: wrong value for this property. It takes a whole number (not bool, not floating point). You gave bool.")
cppreflectui_compile_fail_message(props_narrowing static_assert "crui: wrong value for this property. It takes a whole number (not bool, not floating point). You gave double.")
cppreflectui_compile_fail(units_negative_time "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_seconds_negative "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_seconds_too_long "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_rgb_too_large "contract predicate is false in constant expression")
cppreflectui_compile_fail(values_token_not_whole "contract predicate is false in constant expression")
cppreflectui_compile_fail(values_token_not_whole_negative "contract predicate is false in constant expression")
cppreflectui_compile_fail(props_out_of_range "contract predicate is false in constant expression")
cppreflectui_compile_fail(props_negative_unsigned "contract predicate is false in constant expression")
cppreflectui_compile_fail(props_negative_unsigned_folded "contract predicate is false in constant expression")
# The same mistakes inside a larger expression. GCC 16.2 folds such a call without its
# contracts, so each of these compiled before crui/detail/checked.hpp.
cppreflectui_compile_fail(units_negative_time_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_seconds_negative_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_seconds_too_long_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_rgb_too_large_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_count_too_large "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_count_too_large_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(values_token_not_whole_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(values_strict_out_of_range_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(match_not_an_enumerator "contract predicate is false in constant expression")
cppreflectui_compile_fail(match_not_an_enumerator_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail_message(style_needs_token static_assert "crui: wrong value for this property. It takes a design token (for example tok.space.md) or crui::raw(...), holding a length (120 * crui::px, 50 * crui::pct or crui::size_content). You gave crui::length. A bare value is no token: write crui::raw(...) around it, or take it from the token file.")
cppreflectui_compile_fail_message(style_raw_color static_assert "crui: wrong value for this property. It takes a design token (for example tok.space.md) or crui::raw(...), holding a color (crui::rgb(0x1b2430)). You gave a color. A bare value is no token: write crui::raw(...) around it, or take it from the token file.")
cppreflectui_compile_fail_message(theme_needs_token static_assert "crui: wrong value for this property. It takes a design token (for example tok.space.md) or crui::raw(...), holding a length (120 * crui::px, 50 * crui::pct or crui::size_content). You gave crui::length. A bare value is no token: write crui::raw(...) around it, or take it from the token file.")
cppreflectui_compile_fail_message(theme_not_a_value constexpr "crui: a theme or a crui::on cannot hold the style property 'enabled': LVGL keeps no value for it in a style. Leave it out, or set it in the node's own style.")
cppreflectui_compile_fail(encoded_image_not_a_picture "crui::encoded_image takes a PNG or a JPEG file, and this is neither")
cppreflectui_compile_fail(encoded_image_progressive "this JPEG file is progressive, or of another form than baseline")
cppreflectui_compile_fail(encoded_image_empty "this picture is 0 x 0 pixels. LVGL holds a picture of 1 to 65535 pixels each way")
cppreflectui_compile_fail(encoded_image_cut "this JPEG file is damaged: it does not say how large its picture is")
cppreflectui_compile_fail(encoded_image_needs_png "LVGL is built without its PNG decoder. Turn it on in CMake, before CppReflectUI is added: set\\(CPPREFLECTUI_PNG ON\\)")
target_compile_options(fail_encoded_image_needs_png PRIVATE -ULV_USE_LODEPNG)  # as a build without the option
cppreflectui_compile_fail(encoded_image_needs_jpeg "LVGL is built without its JPEG decoder. Turn it on in CMake, before CppReflectUI is added: set\\(CPPREFLECTUI_JPEG ON\\)")
target_compile_options(fail_encoded_image_needs_jpeg PRIVATE -ULV_USE_TJPGD)
cppreflectui_compile_fail(image_not_a_png "this is not a PNG file. Embed one")
cppreflectui_compile_fail(mask_not_a_png "this is not a PNG file. Embed one")
cppreflectui_compile_fail(image_too_large "this picture is 200 x 100 pixels, and the compiler decodes at most 16384 .*raise limits.compile_time_image in the settings")
cppreflectui_compile_fail(image_row_too_long "this picture is 16384 x 1 pixels, with rows of 65536 bytes. LVGL holds a picture of at most 65535")
cppreflectui_compile_fail(image_two_rules "at_most_one_color_rule")
cppreflectui_compile_fail(image_too_wide "this picture is 70000 x 1 pixels, with rows of [0-9]+ bytes. LVGL holds a picture of at most 65535")
cppreflectui_compile_fail(image_deep "this PNG file has 16 bits or fewer than 8 bits for each channel, or is interlaced")
cppreflectui_compile_fail(image_interlaced "this PNG file has 16 bits or fewer than 8 bits for each channel, or is interlaced")
cppreflectui_compile_fail(image_short "this PNG file is damaged: it does not hold as many pixels as it says")
cppreflectui_compile_fail(image_bad_filter "this PNG file is damaged: a row has a filter that the format does not know")
cppreflectui_compile_fail(scaled_font_needs_ttf "crui::scaled_font needs LVGL's TinyTTF, which is off. Turn it on in CMake, before CppReflectUI is added: set\\(CPPREFLECTUI_TTF ON\\)")
target_compile_options(fail_scaled_font_needs_ttf PRIVATE -ULV_USE_TINY_TTF)  # as a build without the option
cppreflectui_compile_fail(scaled_font_raw_needs_ttf "crui::scaled_font needs LVGL's TinyTTF, which is off")
target_compile_options(fail_scaled_font_raw_needs_ttf PRIVATE -ULV_USE_TINY_TTF)
cppreflectui_compile_fail(scaled_font_plain_size "the size of a font comes from a typography token")
cppreflectui_compile_fail(scaled_font_bound_to_number "crui::bind\\(font\\) is for a font property of a style")
cppreflectui_compile_fail_message(theme_bound_font constexpr "crui: a theme, a look and a crui::on hold constants: a value bound with crui::bind follows a state, and a bound font is drawn on the device. Bind it in the widget's own style: .style = crui::style({...}).")
cppreflectui_compile_fail_message(on_unknown_part constexpr "crui: widgets have no part 'knop'. The parts: main, scrollbar, indicator, knob, selected, items, cursor, custom_first.")
cppreflectui_compile_fail_message(on_state_as_part constexpr "crui: 'pressed' is a state. crui::on takes the part first, then the state: crui::on(\"knob\", \"pressed\", {...}).")
cppreflectui_compile_fail_message(on_unknown_state constexpr "crui: widgets have no state 'presed'. The states: default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4.")
cppreflectui_compile_fail_message(on_part_as_state constexpr "crui: 'indicator' is a part. crui::on takes the part first, then the state: crui::on(\"indicator\", \"pressed\", {...}).")
cppreflectui_compile_fail_message(on_unknown_name constexpr "crui: 'knop' is neither a part nor a state. The parts: main, scrollbar, indicator, knob, selected, items, cursor, custom_first. The states: default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4.")
cppreflectui_compile_fail_message(on_any constexpr "crui: 'any' is neither a part nor a state. The parts: main, scrollbar, indicator, knob, selected, items, cursor, custom_first. The states: default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4.")
cppreflectui_compile_fail_message(on_inside_on constexpr "crui: a crui::on cannot hold another crui::on. Put them side by side: base | crui::on(\"knob\", {...}) | crui::on(\"knob\", \"pressed\", {...}).")
cppreflectui_compile_fail_message(on_not_a_value constexpr "crui: a theme or a crui::on cannot hold the style property 'enabled': LVGL keeps no value for it in a style. Leave it out, or set it in the node's own style.")
cppreflectui_compile_fail_message(on_bound_font constexpr "crui: a theme, a look and a crui::on hold constants: a value bound with crui::bind follows a state, and a bound font is drawn on the device. Bind it in the widget's own style: .style = crui::style({...}).")
cppreflectui_compile_fail_message(on_in_part_slot static_assert "crui: crui::on goes in .style, because it names its own part and state. Write .style = base | crui::on(\"knob\", \"pressed\", {...}) instead of .style_knob = crui::on(...).")
cppreflectui_compile_fail_message(theme_on_in_part_slot constexpr "crui: crui::on goes in .style, because it names its own part and state. Write .style = base | crui::on(\"knob\", \"pressed\", {...}) instead of .style_knob = crui::on(...).")
cppreflectui_compile_fail(font_needs_token "It takes a font from a typography token .*or crui::raw\\(font\\) for a font that no token names")
cppreflectui_compile_fail(font_not_a_font "this is not a TrueType font file. Embed a .ttf file")
cppreflectui_compile_fail(font_no_outlines "this font has no TrueType outlines")
cppreflectui_compile_fail(font_lacks_table "this font file lacks a table that CppReflectUI reads")
cppreflectui_compile_fail(font_size_out_of_range "a font size is from 4 px to 255 px")
cppreflectui_compile_fail(program_heap_off "LVGL keeps a heap of its own in this build")
cppreflectui_compile_fail(font_sizes_backwards "a range of font sizes goes from the smallest size to the largest")
cppreflectui_compile_fail(font_no_glyph "the font file has no glyph for the character U\\+0416")
cppreflectui_compile_fail(font_ascii_plus_no_glyph "the font file has no glyph for the character U\\+0416")
cppreflectui_compile_fail_message(font_ascii_plus_not_utf8 constexpr "crui: crui::ascii_plus takes UTF-8 text, and byte 1 of it is not part of a UTF-8 character.")
cppreflectui_compile_fail_message(font_ascii_plus_too_many constexpr "crui: a font holds at most 255 characters, and the 95 of the default set and the 161 you add are 256. Make a second font for the others.")
cppreflectui_compile_fail_message(font_latin1_plus_not_utf8 constexpr "crui: crui::latin1_plus takes UTF-8 text, and byte 1 of it is not part of a UTF-8 character.")
cppreflectui_compile_fail_message(font_latin1_plus_too_many constexpr "crui: a font holds at most 255 characters, and the 191 of crui::latin1 and the 65 you add are 256. Make a second font for the others.")
cppreflectui_compile_fail(font_glyph_too_large "a glyph of this font is larger than LVGL's font format holds")
cppreflectui_compile_fail(font_glyph_too_tall "a glyph of this font is larger than LVGL's font format holds")
cppreflectui_compile_fail(font_too_many_characters "a font holds at most 255 characters")
cppreflectui_compile_fail(font_bitmap_too_large "the pixels of this font take 1538941 bytes. LVGL's font format holds at most 1048575")
cppreflectui_compile_fail_message(typeface_no_file constexpr "crui: the typeface has no file for the family 'Montserrat' at weight 700. Add it: crui::typeface({{\"Montserrat\", 700, its_ttf}}).")
cppreflectui_compile_fail_message(typeface_too_many_files constexpr "crui: a typeface has at most eight files.")
cppreflectui_compile_fail(signal_numerals_not_a_numeral "the typeface has no file for the family 'Barlow' at weight 500. Add it")
cppreflectui_compile_fail_message(style_wrong_token static_assert "crui: wrong value for this property. It takes a design token (for example tok.space.md) or crui::raw(...), holding a length (120 * crui::px, 50 * crui::pct or crui::size_content). You gave crui::token<lv_color_t>.")
cppreflectui_compile_fail_message(token_bad_alias constexpr "crui: design tokens: 'color.primary': the alias {color.brand} points at nothing.")
cppreflectui_compile_fail_message(token_bad_color constexpr "crui: design tokens: 'color.primary': the color '#33zz66' has the character 'z', which is not a hex digit. Write it as #rgb or #rrggbb.")
cppreflectui_compile_fail_message(token_color_alpha constexpr "crui: design tokens: 'card.shadow': the color '#01020380' has an alpha channel, which a color token does not carry. Write it as #rrggbb and give the opacity its own token.")
# The forms from before the Design Tokens Format 2025.10 are errors unless rules.tokens_legacy_values is set.
cppreflectui_compile_fail_message(token_legacy_color constexpr "crui: design tokens: 'c.ink' is written \"#3366ff\", a form from before the Design Tokens Format 2025.10. The standard writes it as {\"colorSpace\": \"srgb\", \"components\": [0.2, 0.4, 1], \"hex\": \"#3366ff\"}. Run python3 tools/dtcg_fix.py on the token file, or set rules.tokens_legacy_values in the settings while the files convert")
cppreflectui_compile_fail_message(token_legacy_dimension constexpr "crui: design tokens: 's.gap' is written \"8px\", a form from before the Design Tokens Format 2025.10. The standard writes it as {\"value\": 8, \"unit\": \"px\"}. Run python3 tools/dtcg_fix.py on the token file, or set rules.tokens_legacy_values in the settings while the files convert")
cppreflectui_compile_fail_message(token_legacy_duration constexpr "crui: design tokens: 't.fast' is written \"200ms\", a form from before the Design Tokens Format 2025.10. The standard writes it as {\"value\": 200, \"unit\": \"ms\"}. Run python3 tools/dtcg_fix.py on the token file, or set rules.tokens_legacy_values in the settings while the files convert")
cppreflectui_compile_fail_message(token_legacy_number constexpr "crui: design tokens: 's.gap' is written 8, a form from before the Design Tokens Format 2025.10. The standard writes it as {\"value\": 8, \"unit\": \"px\"}. Run python3 tools/dtcg_fix.py on the token file, or set rules.tokens_legacy_values in the settings while the files convert")
cppreflectui_compile_fail_message(token_legacy_member constexpr "crui: design tokens: 't.body' member 'fontSize' is written \"16px\", a form from before the Design Tokens Format 2025.10. The standard writes it as {\"value\": 16, \"unit\": \"px\"}. Run python3 tools/dtcg_fix.py on the token file, or set rules.tokens_legacy_values in the settings while the files convert")
cppreflectui_compile_fail_message(token_legacy_in_list constexpr "crui: design tokens: 's.lift' member 'offsetX' is written \"0px\", a form from before the Design Tokens Format 2025.10. The standard writes it as {\"value\": 0, \"unit\": \"px\"}. Run python3 tools/dtcg_fix.py on the token file, or set rules.tokens_legacy_values in the settings while the files convert")
cppreflectui_compile_fail_message(token_color_no_hash constexpr "crui: design tokens: 'color.brand': the color 'x123456' is not #rgb or #rrggbb.")
cppreflectui_compile_fail_message(token_color_too_long constexpr "crui: design tokens: 'color.brand': the color '#1122334455' is not #rgb or #rrggbb.")
cppreflectui_compile_fail_message(token_color_too_short constexpr "crui: design tokens: 'color.brand': the color '#' is not #rgb or #rrggbb.")
cppreflectui_compile_fail_message(token_color_five_digits constexpr "crui: design tokens: 'color.brand': the color '#12345' is not #rgb or #rrggbb.")
cppreflectui_compile_fail_message(token_color_two_components constexpr "crui: design tokens: 'color.brand': a color needs a hex string or three components, and this one has 2.")
cppreflectui_compile_fail_message(token_duration_unit_h constexpr "crui: design tokens: 'time.fast': the duration unit 'h' is not ms or s.")
cppreflectui_compile_fail_message(token_duration_unit_us constexpr "crui: design tokens: 'time.fast': the duration unit 'us' is not ms or s.")
cppreflectui_compile_fail_message(token_length_unit_bang constexpr "crui: design tokens: 'space.gap': the dimension unit '!' is not px, rem or %.")
cppreflectui_compile_fail_message(token_unit_without_number constexpr "crui: design tokens: 'space.gap': 'px' has no number before its unit.")
cppreflectui_compile_fail_message(token_bad_weight constexpr "crui: design tokens: 'type.weight': the font weight 'thin' is not a number, normal or bold.")
cppreflectui_compile_fail_message(token_gradient_not_a_list constexpr "crui: design tokens: 'fill.sky': a gradient token must be a list of at most eight stops, and this one is not a list.")
cppreflectui_compile_fail_message(token_alias_too_deep constexpr "crui: design tokens: 'g.t8': the alias {g.t9} follows more than 8 aliases in a row, the most CppReflectUI follows. Point the first alias of the chain nearer its value.")
# set<"value", "range">(...): the names are checked at compile time.
cppreflectui_compile_fail_message(set_names_unknown constexpr "crui: set<\"vlaue\", ...>: arc has no property 'vlaue'. Did you mean 'value'? The nearest: <<names>>.")
cppreflectui_compile_fail_message(set_names_twice constexpr "crui: set<...> names the property 'value' twice. Name each property once.")
cppreflectui_compile_fail_message(set_names_twice_later constexpr "crui: set<...> names the property 'value' twice. Name each property once.")
cppreflectui_compile_fail_message(set_names_wrong_type static_assert "crui: wrong value for this property. It takes a whole number (not bool, not floating point). You gave a text.")
cppreflectui_compile_fail_message(no_flex_row static_assert "crui::row and crui::column lay out their children with LVGL's flex, and this LVGL is built without it (LV_USE_FLEX 0). Turn LV_USE_FLEX on, or lay the children out yourself in a crui::group.")
target_compile_definitions(fail_no_flex_row PRIVATE LV_USE_FLEX=0 LV_USE_LIST=0 LV_USE_MENU=0)
cppreflectui_compile_fail_message(token_alias_circle constexpr "crui: design tokens: 'g.a': the alias {g.b} goes in a circle.")
cppreflectui_compile_fail_message(token_ref_missing constexpr "crui: design tokens: 'tile.bg_color': the alias {color.surfce} points at nothing, in this file or in the 1 file it refers to.")
cppreflectui_compile_fail_message(token_ref_group constexpr "crui: design tokens: 'tile.bg_color': the alias {color} points at a group, not a token.")
cppreflectui_compile_fail_message(token_ref_shadowed constexpr "crui: design tokens: the token 'color.surface' is in this file and in signal_like, the file it refers to, and the settings forbid that (allow.shadowed_tokens is false). Rename the token, or allow it: this file's token then wins for every alias")
cppreflectui_compile_fail(token_ref_too_many "crui::tokens_over: a token file refers to at most four files. Name fewer, or merge two of them.")
# GCC's own message: the constraint of crui::resolved_tokens refuses what is no embedded document.
cppreflectui_compile_fail(resolver_not_array "resolver_arguments")
cppreflectui_compile_fail(resolver_not_text "resolver_arguments")
cppreflectui_compile_fail_message(resolver_missing_file constexpr "crui::resolved_tokens: the resolver names the file 'day.json', and crui::token_files holds no file of that name. It holds 'tokens.json', 'days.json'. Add crui::token_file<\"day.json\", <its array>>")
cppreflectui_compile_fail_message(resolver_unknown_context constexpr "crui::resolved_tokens: the modifier 'mode' has no context 'night'. Its contexts are 'day', 'dusk'")
cppreflectui_compile_fail_message(resolver_not_json constexpr "crui::resolved_tokens: the resolver document is not a JSON object")
cppreflectui_compile_fail_message(resolver_bad_ref constexpr "crui::resolved_tokens: resolutionOrder names 'day.json'. It names a set or a modifier of this document: \"#/sets/<name>\" or \"#/modifiers/<name>\"")
cppreflectui_compile_fail_message(resolver_ref_nothing constexpr "crui::resolved_tokens: resolutionOrder names '#/sets/none', which this document does not hold")
cppreflectui_compile_fail_message(resolver_modifier_empty constexpr "crui::resolved_tokens: the modifier 'mode' has no \"contexts\" object")
cppreflectui_compile_fail_message(resolver_no_file constexpr "crui::resolved_tokens: the resolver's resolutionOrder names no file")
cppreflectui_compile_fail_message(resolver_inline_tokens constexpr "crui::resolved_tokens: a source of a set or a context is {\"$ref\": \"<file>.json\"}: tokens written in the resolver itself are not read yet")
cppreflectui_compile_fail_message(resolver_source_ref constexpr "crui::resolved_tokens: a source of a set or a context is {\"$ref\": \"<file>.json\"}: tokens written in the resolver itself are not read yet")
cppreflectui_compile_fail_message(resolver_long_context constexpr "crui::resolved_tokens: the name of a context has at most 31 characters")
# GCC's own message: an input names a modifier that the resolver does not have. It comes before our code runs.
cppreflectui_compile_fail(resolver_unknown_modifier "could not convert '{\"day\"}' from '<brace-enclosed initializer list>' to 'crui::detail::resolver_inputs_of<resolver, true>::type'")
cppreflectui_compile_fail_message(resolver_missing_input constexpr "crui::resolved_tokens: the modifier 'mode' has no default, and no context is given: write {.mode = \"<context>\"}")
cppreflectui_compile_fail_message(resolver_context constexpr "crui::resolved_tokens: the modifier 'mode' has \"context\". The Resolver Module 2025.10 writes \"contexts\"")
cppreflectui_compile_fail_message(resolver_too_many constexpr "crui::resolved_tokens: one reading of the resolver has 6 files; a token file refers to at most four")
cppreflectui_compile_fail(token_value_at_end "contract predicate is false")
cppreflectui_compile_fail_message(token_bezier_three_numbers constexpr "crui: design tokens: 'ease.out': a cubicBezier token must be a list of four numbers, and this one has 3.")
cppreflectui_compile_fail_message(token_bezier_not_a_list constexpr "crui: design tokens: 'ease.out': a cubicBezier token must be a list of four numbers, and this one is not a list.")
cppreflectui_compile_fail_message(token_gradient_nine_stops constexpr "crui: design tokens: 'fill.sky': a gradient token must be a list of at most eight stops, and this one has 9.")
cppreflectui_compile_fail(token_value_past_end "contract predicate is false")
cppreflectui_compile_fail_message(token_bad_unit constexpr "crui: design tokens: 'space.md': the dimension unit 'pt' is not px, rem or %.")
cppreflectui_compile_fail(token_misspelled "has no member named 'primry'")
cppreflectui_compile_fail_message(token_bad_shadow constexpr "crui: design tokens: 'card.shadow': this composite token has no 'blur'. Add it.")
cppreflectui_compile_fail(units_decidegrees_not_tenths "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_decidegrees_not_tenths_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_decidegrees_number_not_tenths "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_decidegrees_number_not_tenths_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_decidegrees_too_large "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_decidegrees_too_large_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(values_token_decidegrees_not_tenths "contract predicate is false in constant expression")
cppreflectui_compile_fail(values_token_decidegrees_not_tenths_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(units_fraction_for_whole_angle "this takes an angle in whole degrees, and the value may have a fraction of a degree")
cppreflectui_compile_fail_message(props_fraction_for_whole_angle static_assert "crui: wrong value for this property. It takes an angle in whole degrees (90 * crui::deg). You gave crui::decidegrees.")
cppreflectui_compile_fail_message(bind_angle_to_decidegrees static_assert "crui: this property is in tenths of a degree, and a state of crui::angle holds whole degrees. Give the state the type of the property: `crui::state<crui::decidegrees> turn{90 * crui::deg};`.")
cppreflectui_compile_fail(angle_header_not_read "'lv_dial_set_rotation' takes or returns an angle, and only LVGL's doc comment says .*angle_header_not_read.cpp. Add that header to angle_headers")
cppreflectui_compile_fail(angle_mark_not_found "no doc comment in LVGL's headers says '0.1 degree' any more")
cppreflectui_compile_fail_message(on_bound_value constexpr "crui: a theme, a look and a crui::on hold constants: a value bound with crui::bind follows a state, and a bound font is drawn on the device. Bind it in the widget's own style: .style = crui::style({...}).")
cppreflectui_compile_fail_message(bind_style_wrong_type static_assert "crui: this property takes a design token (for example tok.space.md) or crui::raw(...), holding a whole number (not bool, not floating point), and the state holds bool. A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.")
cppreflectui_compile_fail_message(bind_style_degrees static_assert "crui: this property is in tenths of a degree, and a state of crui::angle holds whole degrees. Give the state the type of the property: `crui::state<crui::decidegrees> turn{90 * crui::deg};`.")
cppreflectui_compile_fail_message(bind_style_percent_length static_assert "crui: this property takes a design token (for example tok.space.md) or crui::raw(...), holding a length (120 * crui::px, 50 * crui::pct or crui::size_content), and the state holds crui::percent. A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.")
cppreflectui_compile_fail_message(bind_style_font_state static_assert "crui: this property takes a font from a typography token (`type(tok.text.title)` with a crui::typeface, see crui/font.hpp), or crui::raw(font) for a font that no token names, and the state holds const _lv_font_t*. A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.")
cppreflectui_compile_fail(bind_style_percent_length_plain "the state holds crui::percent")
cppreflectui_compile_fail(bind_style_font_state_plain "the state holds const _lv_font_t\\*")
cppreflectui_compile_fail_message(bind_style_shorthand_other_type constexpr "crui: this shorthand does not follow a state, because its long forms hold another type. Bind each long form.")
cppreflectui_compile_fail_message(on_bound_shorthand constexpr "crui: a theme, a look and a crui::on hold constants: a value bound with crui::bind follows a state, and a bound font is drawn on the device. Bind it in the widget's own style: .style = crui::style({...}).")
cppreflectui_compile_fail_message(on_overridden_bound_shorthand constexpr "crui: a theme, a look and a crui::on hold constants: a value bound with crui::bind follows a state, and a bound font is drawn on the device. Bind it in the widget's own style: .style = crui::style({...}).")
cppreflectui_compile_fail_message(theme_overridden_bound_shorthand constexpr "crui: a theme, a look and a crui::on hold constants: a value bound with crui::bind follows a state, and a bound font is drawn on the device. Bind it in the widget's own style: .style = crui::style({...}).")
cppreflectui_compile_fail_message(each_style_row_field static_assert "crui: a style value follows a state, not a field of a row: crui::each sets a row's properties from its fields, and a style has no setter of a row. Bind a property of the row (.text, .value, .checked, .hidden), or give the row a look.")
cppreflectui_compile_fail_message(bind_wrong_type static_assert "crui: this property takes a whole number (not bool, not floating point), and the state holds bool. A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.")
cppreflectui_compile_fail_message(bind_format_not_text static_assert "crui: crui::bind(state, format) is for text properties only, and this property takes a whole number (not bool, not floating point). Bind the state without a format: crui::bind(state).")
cppreflectui_compile_fail_message(state_bad_type static_assert "crui: a state holds a quantity (`0 * km / h`, with mp-units), a struct with one integer, bool or enum member, a bool, an enum, a length (`10 * crui::px`), an lv_color_t or a pointer (for text: const char*). This state's type is double.")
cppreflectui_compile_fail_message(bind_two_values static_assert "crui: this property takes a width or x (120 * crui::px, 50 * crui::pct or crui::size_content, not a vertical length), then a height or y (120 * crui::px, 50 * crui::pct or crui::size_content, not a horizontal length), and the state holds offset. A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.")
cppreflectui_compile_fail(config_too_late "specialization of .crui::cfg<crui::override>. after instantiation")
# Each part of CppReflectUI that a project can forbid, with the message that names the setting.
cppreflectui_compile_fail(restrict_ui_scheduler "crui: crui::ui_scheduler needs threads, and this project does not allow them \\(allow\\.threads\\)\\.")
cppreflectui_compile_fail(restrict_post "crui: crui::ui_scheduler::post needs allocation, and this project does not allow it \\(allow\\.allocation\\)\\. It keeps each piece of posted work on the heap until the UI thread runs it\\.")
cppreflectui_compile_fail(restrict_encode_png "crui: crui::encode_png needs allocation, and this project does not allow it \\(allow\\.allocation\\)\\. The bytes of the file are a std::vector\\.")
cppreflectui_compile_fail(restrict_write_png "crui: crui::write_png needs files, and this project does not allow them \\(allow\\.files\\)\\.")
cppreflectui_compile_fail(restrict_encode_png_frame "crui: crui::encode_png needs allocation, and this project does not allow it \\(allow\\.allocation\\)\\. The bytes of the file are a std::vector\\.")
cppreflectui_compile_fail(restrict_write_png_frame "crui: crui::write_png needs files, and this project does not allow them \\(allow\\.files\\)\\.")
cppreflectui_compile_fail(restrict_mcp_server "crui: crui::mcp::server needs allocation, and this project does not allow it \\(allow\\.allocation\\)\\. Its answers are std::string\\.")
cppreflectui_compile_fail(restrict_mcp_serve "crui: crui::mcp::server::serve needs files, and this project does not allow them \\(allow\\.files\\)\\. It reads and writes standard streams\\.")
cppreflectui_compile_fail_message(restrict_runtime static_assert "crui: crui::runtime needs floating point, and this project does not allow it (allow.floating_point). It reads the numbers of a document as double.")
cppreflectui_compile_fail_message(restrict_spawn static_assert "crui: crui::spawn needs allocation, and this project does not allow it (allow.allocation). A task's frame is taken while the program runs, in a number the compiler does not know; until tasks get a fixed region of memory of their own, a program without allocation runs no task.")
cppreflectui_compile_fail_message(restrict_spawn_owned static_assert "crui: crui::spawn needs allocation, and this project does not allow it (allow.allocation). A task's frame is taken while the program runs, in a number the compiler does not know; until tasks get a fixed region of memory of their own, a program without allocation runs no task.")
cppreflectui_compile_fail(restrict_from_file "crui: crui::ui_scheduler needs threads, and this project does not allow them \\(allow.threads in settings/restricted.json\\).")
cppreflectui_settings_header(${CMAKE_CURRENT_SOURCE_DIR}/settings/restricted.json settings/restricted.json
                       ${CMAKE_CURRENT_BINARY_DIR}/cppreflectui-settings/restricted restricted_hash)
target_compile_options(fail_restrict_from_file PRIVATE -include ${CMAKE_CURRENT_BINARY_DIR}/cppreflectui-settings/restricted/settings.hpp)
# Each mistake in a settings file, with the message that names it.
# A settings file and a specialization of crui::cfg at once: the compiler shows the line of the
# file's header that says what to do.
cppreflectui_compile_fail(settings_both_forms "crui: the settings of this project are in settings/project.json\\; use the file or a specialization of crui::cfg, not both")
cppreflectui_settings_header(${CMAKE_CURRENT_SOURCE_DIR}/settings/project.json settings/project.json
                       ${CMAKE_CURRENT_BINARY_DIR}/cppreflectui-settings/fail both_forms_hash)
target_compile_options(fail_settings_both_forms PRIVATE -include ${CMAKE_CURRENT_BINARY_DIR}/cppreflectui-settings/fail/settings.hpp)
cppreflectui_compile_fail_message(settings_unknown_key static_assert "crui: test.json: unknown key 'thread' in allow. Did you mean 'threads'? The keys of allow: allocation, threads, files, floating_point, shadowed_tokens.")
cppreflectui_compile_fail_message(settings_unknown_section static_assert "crui: test.json: unknown key 'alow'. Did you mean 'allow'? The keys of the file: allow, rules, limits, hardware.")
cppreflectui_compile_fail_message(settings_not_bool static_assert "crui: test.json: allow.threads takes true or false, not \"no\".")
cppreflectui_compile_fail_message(settings_section_not_object static_assert "crui: test.json: rules takes an object of settings, not true. Its keys: raw_style_values, raw_integer_state, tokens_legacy_values, unreadable_text, small_touch_targets, undrawn_text.")
cppreflectui_compile_fail_message(settings_not_json static_assert "crui: test.json: the file is not well-formed JSON. At line 1, column 12 it expects a key in quotes or '}', and the file ends there.")
cppreflectui_compile_fail_message(settings_not_object static_assert "crui: test.json: the file takes an object of settings, not [1, 2]. Its keys: allow, rules, limits, hardware.")
cppreflectui_compile_fail_message(settings_amount_plain static_assert "crui: test.json: limits.compile_time_image takes a value and a unit, as {\"value\": 4, \"unit\": \"px\"}, not 16384. Its units: px.")
cppreflectui_compile_fail_message(settings_unknown_unit static_assert "crui: test.json: limits.compile_time_image has the unit 'pix'. Did you mean 'px'? Its units: px.")
cppreflectui_compile_fail_message(settings_negative static_assert "crui: test.json: limits.compile_time_image is -1 px, and a limit cannot be negative.")
cppreflectui_compile_fail_message(settings_too_large static_assert "crui: test.json: limits.compile_time_image is 1e300 px, more than a limit can hold.")
cppreflectui_compile_fail_message(settings_fraction static_assert "crui: test.json: limits.compile_time_image is 0.5 px, which is no whole number of px.")
cppreflectui_compile_fail_message(state_plain_int static_assert "crui: a state of a plain integer does not say what the number is. If it is a measure, give it a unit with mp-units: `crui::state speed{0 * km / h};`. If it counts things, use crui::counter: `crui::state clicks{crui::counter{}};`. For anything else, name it: `struct tab_index { int value; };`. To allow plain integers, set rules.raw_integer_state in the settings.")
cppreflectui_compile_fail(units_wrong_axis "It takes a width or x .*not a vertical length")
cppreflectui_compile_fail(units_bool_count "no match for 'operator\\*'")
cppreflectui_compile_fail_message(bind_printf_format constexpr "crui: a text binding format needs exactly one {} for the value, for example \"{} km/h\".")
cppreflectui_compile_fail(quantity_wrong_dimension "no match for .operator=")
cppreflectui_compile_fail(quantity_lossy "no match for .operator=")
cppreflectui_compile_fail(quantity_floating "a quantity in a state needs an integer number for now")
cppreflectui_compile_fail_message(computed_plain_int static_assert "crui: the function of a crui::computed returns a plain integer, which does not say what the number is. Return a quantity (the difference of two speeds is one), a crui::counter, or a named type: `struct tab_index { int value; };`. To allow plain integers, set rules.raw_integer_state in the settings.")
cppreflectui_compile_fail_message(computed_bad_result static_assert "crui: the function of a crui::computed returns double, which a state cannot hold. Return a quantity with an integer number (`s - l`, with mp-units), a struct with one integer, bool or enum member, a bool, an enum, an lv_color_t or a pointer (for text: const char*). For a side effect, use crui::effect.")
cppreflectui_compile_fail_message(computed_wrong_arguments static_assert "crui: the function of a crui::computed takes the values of its dependencies, in their order: (crui::counter, bool). Take each by value or by const reference. It is called as const: a `mutable` lambda does not fit.")
cppreflectui_compile_fail_message(computed_not_a_state static_assert "crui: a dependency of a crui::computed must be a crui::state or a crui::computed that outlives it. Pass the object itself, as in `crui::computed{f, speed}`: not its value (`speed.get()`) and not a temporary.")
cppreflectui_compile_fail_message(computed_temporary static_assert "crui: a dependency of a crui::computed must be a crui::state or a crui::computed that outlives it. Pass the object itself, as in `crui::computed{f, speed}`: not its value (`speed.get()`) and not a temporary.")
cppreflectui_compile_fail_message(computed_constexpr constexpr "crui: a crui::computed cannot be a constexpr variable: binding it writes to it. Write `constinit crui::computed`, as for a state.")
cppreflectui_compile_fail_message(effect_wrong_arguments static_assert "crui: the function of a crui::effect takes the values of its dependencies, in their order: (crui::counter). Take each by value or by const reference.")
cppreflectui_compile_fail_message(effect_not_a_state static_assert "crui: a dependency of a crui::effect must be a crui::state or a crui::computed that outlives it. Pass the object itself, as in `crui::effect{f, speed}`: not its value (`speed.get()`) and not a temporary.")
cppreflectui_compile_fail_message(bind_computed_wrong_type static_assert "crui: this property takes a whole number (not bool, not floating point), and the state holds bool. A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.")
cppreflectui_compile_fail(first_mixed_handlers "in crui::first, give a handler to every item")
cppreflectui_compile_fail_message(animate_state_not_a_number deleted "crui: an animation moves a state of one whole number: a length, a crui::percent, a crui::counter, a named number, an integer or a quantity with an integer number. A bool, an enum, a colour and a text change at once: assign them.")
cppreflectui_compile_fail(animate_not_a_number "no matching function for call to .animate.crui::view<crui::detail::fixed<6>.\"label\"}>&, <brace-enclosed initializer list>")
cppreflectui_compile_fail(animate_needs_unit "It takes a width or x .*You gave int")
cppreflectui_compile_fail(animate_one_end "an animation needs both ends: .property = {from, to}")
cppreflectui_compile_fail(animate_mixed_units "contract predicate is false in constant expression")
cppreflectui_compile_fail(animate_mixed_units_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail(animate_size_content "contract predicate is false in constant expression")
cppreflectui_compile_fail(animate_then_bad_handler "no matching function for call to .*then")
# crui::in names the part and the state of a style animation (include/crui/animate.hpp).
cppreflectui_compile_fail_message(in_three_names static_assert "crui: crui::in takes a part and a state at most: crui::in<\"knob\", \"pressed\">(view).")
cppreflectui_compile_fail_message(in_state_first constexpr "crui: 'pressed' is a state. crui::in takes the part first, then the state: crui::in<\"knob\", \"pressed\">(view).")
cppreflectui_compile_fail_message(in_part_second constexpr "crui: 'indicator' is a part. crui::in takes the part first, then the state: crui::in<\"indicator\", \"pressed\">(view).")
cppreflectui_compile_fail_message(in_unknown_part constexpr "crui: widgets have no part 'knop'. The parts: main, scrollbar, indicator, knob, selected, items, cursor, custom_first.")
cppreflectui_compile_fail_message(in_unknown_state constexpr "crui: widgets have no state 'presed'. The states: default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4.")
cppreflectui_compile_fail_message(in_unknown_name constexpr "crui: 'pressd' is neither a part nor a state. The parts: main, scrollbar, indicator, knob, selected, items, cursor, custom_first. The states: default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4.")
cppreflectui_compile_fail(in_widget_setter "no matching function for call to .animate")
# display.follow takes the state of an enum.
cppreflectui_compile_fail(follow_not_an_enum "no matching function for call to .*follow|constraints not satisfied")
cppreflectui_compile_fail(animate_style_plain_number "It takes an opacity .50 \\* crui::pct.. You gave int")
cppreflectui_compile_fail(post_not_callable "no matching function for call to .crui::ui_scheduler::post")
cppreflectui_compile_fail_message(match_missing_case static_assert "crui::match does not cover: sport. Add an arm for each, or a last arm `crui::otherwise.then(...)`.")
cppreflectui_compile_fail_message(match_duplicate_case static_assert "crui::match has two arms for eco. Each value needs exactly one.")
cppreflectui_compile_fail_message(match_other_enum static_assert "crui::match on page has an arm with a value of look. Name a value of page: crui::is<page::...>.")
cppreflectui_compile_fail_message(match_redundant_otherwise static_assert "crui::match already covers every value, so its crui::otherwise arm can never match. Remove it.")
cppreflectui_compile_fail_message(match_needs_otherwise static_assert "crui::match on this type cannot list every value, so it needs a last arm `crui::otherwise.then(...)`.")
cppreflectui_compile_fail_message(match_two_otherwise static_assert "crui::match has more than one crui::otherwise arm.")
cppreflectui_compile_fail_message(match_otherwise_not_last static_assert "crui::match: crui::otherwise must be the last arm; the arms after it can never match.")
cppreflectui_compile_fail_message(match_not_an_arm deleted "crui::match takes arms: crui::is<...>.then(handler) or crui::otherwise.then(handler). A handler takes the matched value or nothing.")
cppreflectui_compile_fail_message(match_bad_handler deleted "crui::match takes arms: crui::is<...>.then(handler) or crui::otherwise.then(handler). A handler takes the matched value or nothing.")
cppreflectui_compile_fail_message(match_stored deleted "crui::match(value)(arms...) must be one expression: the matcher refers to the value and must not be stored.")
cppreflectui_compile_fail(match_not_comparable "no matching function for call to .match.blob")
cppreflectui_compile_fail(set_wrong_argument "no matching function for call to .*set<.value.>")
cppreflectui_compile_fail_message(set_capturing_handler deleted "crui: a handler in view.set is a function or a lambda that captures nothing: `&function`, `[] { ... }` or `[](crui::event e) { ... }`, or for on_swiped `[](crui::swipe d) { ... }`. For a handler with state, add it to the view with on<LV_EVENT_...>().")
cppreflectui_compile_fail(then_bad_handler "no matching function for call to .*then")
cppreflectui_compile_fail(weak_not_a_view "requires +view_value<V> class crui::weak")
cppreflectui_compile_fail(owned_not_a_view "requires +view_value<V> class crui::owned")
cppreflectui_compile_fail_message(enumerator_unknown_name constexpr "crui: align has no value 'centre'. Its values: default, top_left, top_mid, top_right, bottom_left, bottom_mid, bottom_right, left_mid, right_mid, center, out_top_left, out_top_mid, out_top_right, out_bottom_left, out_bottom_mid, out_bottom_right, out_left_top, out_left_mid, out_left_bottom, out_right_top, out_right_mid, out_right_bottom.")
cppreflectui_compile_fail_message(enumerator_unknown_name_beside_text constexpr "crui: roller_mode has no value 'endless'. Its values: normal, infinite.")
cppreflectui_compile_fail(mount_not_a_tree "no matching function for call to .mount<not_a_tree>")
cppreflectui_compile_fail(mounted_not_a_tree "template constraint failure for .*class crui::mounted")
cppreflectui_compile_fail(place_not_a_tree "no matching function for call to .place<not_a_tree>")
cppreflectui_compile_fail(row_view_not_a_tree "template constraint failure for .*class crui::row_view")
cppreflectui_compile_fail(frame_without_size "crui::frame<Width, Height>: both must be greater than 0")
cppreflectui_compile_fail(band_without_screen "crui::band<Width, Height, Lines>: the screen must be larger than 0")
cppreflectui_compile_fail(band_taller_than_screen "Lines is the height of the band, from 1 to Height")
cppreflectui_compile_fail(kept_frames_without_size "crui::kept_frames<Width, Height>: both must be greater than 0")
cppreflectui_compile_fail(pictures_without_size "crui::pictures<Width, Height, Count>: both must be greater than 0")
cppreflectui_compile_fail(pictures_for_one_page "a slide needs the page that leaves and the one that enters, so Count is at least 2")
cppreflectui_compile_fail(track_one_place "crui::track<Places>: a track keeps at least 2 sightings")
cppreflectui_compile_fail(has_state_no_such_state "crui::has_state: widgets have no state 'ticked'. The states: ")
cppreflectui_compile_fail(display_frame_temporary_panel "it is told which area changed, and the pixels are in the frame")
cppreflectui_compile_fail(display_band_panel_without_pixels "it is given each piece of the screen")

# The quick start of the documentation, built the way its page tells a reader to: as
# a project of its own that fetches CppReflectUI. It compiles LVGL once more, so it runs
# where the build is plain: not under a sanitizer, the analyzer or coverage.
if(NOT CPPREFLECTUI_SANITIZE AND NOT CPPREFLECTUI_ANALYZE AND NOT CPPREFLECTUI_COVERAGE)
  set(CPPREFLECTUI_QUICK_START ${CMAKE_CURRENT_BINARY_DIR}/quick_start)
  add_test(NAME quick_start
           COMMAND ${CMAKE_CTEST_COMMAND} --build-and-test
                   ${PROJECT_SOURCE_DIR}/examples/quick_start ${CPPREFLECTUI_QUICK_START}
                   --build-generator ${CMAKE_GENERATOR}
                   --build-options -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
                                   -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
                                   -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
                                   -DCPPREFLECTUI_LVGL_REF=${CPPREFLECTUI_LVGL_REF}
                                   -DFETCHCONTENT_SOURCE_DIR_CPPREFLECTUI=${PROJECT_SOURCE_DIR}
                                   -DFETCHCONTENT_SOURCE_DIR_LVGL=${lvgl_SOURCE_DIR}
                                   -DFETCHCONTENT_SOURCE_DIR_MP-UNITS=${mp-units_SOURCE_DIR}
                   --test-command quick_start)
  set_tests_properties(quick_start PROPERTIES TIMEOUT 900 FIXTURES_SETUP quick_start_picture)
  # The picture on the page is the one the program writes. LVGL v10 may draw other pixels.
  if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
    add_test(NAME quick_start_picture
             COMMAND ${CMAKE_COMMAND} -E compare_files ${CPPREFLECTUI_QUICK_START}/quick_start.png
                     ${PROJECT_SOURCE_DIR}/docs/media/quick-start.png)
    set_tests_properties(quick_start_picture PROPERTIES FIXTURES_REQUIRED quick_start_picture)
  endif()
endif()

# The example of docs/concepts.md: parts that constrain their parameters with the public concepts.
add_executable(example_parts ${PROJECT_SOURCE_DIR}/examples/parts/main.cpp)
target_link_libraries(example_parts PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_parts COMMAND example_parts)
# It allocates nothing of its own: the build fails for a site that its list lacks (cmake/check_allocations.cmake).
cppreflectui_allocation_sites(example_parts KNOWN ${PROJECT_SOURCE_DIR}/examples/parts/known_allocations.txt)
# An object that calls malloc and is listed nowhere fails the check.
add_library(allocation_sites_fixture OBJECT allocation_sites_fixture.cpp)
add_test(NAME allocation_sites_unlisted
         COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_allocations.py --nm ${CMAKE_NM}
                 --known ${CMAKE_CURRENT_SOURCE_DIR}/allocation_sites_none.txt $<TARGET_OBJECTS:allocation_sites_fixture>)
set_tests_properties(allocation_sites_unlisted PROPERTIES PASS_REGULAR_EXPRESSION
                     "allocation_sites_fixture.cpp calls malloc \\(the C heap\\) and [^ ]*allocation_sites_none.txt does not list it")

# The example of docs/options.md: the texts of an enum's options, and some enumerators left out.
add_executable(example_options ${PROJECT_SOURCE_DIR}/examples/options/main.cpp)
target_link_libraries(example_options PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_options COMMAND example_options)

# The example of docs/lists.md. Its picture is the one on the page.
add_executable(example_lists ${PROJECT_SOURCE_DIR}/examples/lists/main.cpp)
target_compile_options(example_lists PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/lists)
target_link_libraries(example_lists PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_lists_out)
add_test(NAME example_lists COMMAND example_lists WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_lists_out)
set_tests_properties(example_lists PROPERTIES FIXTURES_SETUP example_lists_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_lists_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_lists_out/lists.png
                   ${PROJECT_SOURCE_DIR}/docs/media/lists.png)
  set_tests_properties(example_lists_picture PROPERTIES FIXTURES_REQUIRED example_lists_picture)
endif()

# The window on a long list of docs/lists.md. Its picture is the one on the page.
add_executable(example_long_list ${PROJECT_SOURCE_DIR}/examples/long_list/main.cpp)
target_compile_options(example_long_list PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/long_list)
target_link_libraries(example_long_list PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_long_list_out)
add_test(NAME example_long_list COMMAND example_long_list WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_long_list_out)
set_tests_properties(example_long_list PROPERTIES FIXTURES_SETUP example_long_list_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_long_list_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_long_list_out/long_list.png
                   ${PROJECT_SOURCE_DIR}/docs/media/long_list.png)
  set_tests_properties(example_long_list_picture PROPERTIES FIXTURES_REQUIRED example_long_list_picture)
endif()

# The example of docs/state.md: states, what follows them, and an effect.
add_executable(example_follow ${PROJECT_SOURCE_DIR}/examples/follow/main.cpp)
target_link_libraries(example_follow PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_follow_out)
add_test(NAME example_follow COMMAND example_follow WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_follow_out)
add_executable(example_state ${PROJECT_SOURCE_DIR}/examples/state/main.cpp)
target_link_libraries(example_state PRIVATE cppreflectui::cppreflectui cppreflectui_warnings mp-units::mp-units)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_state_out)
add_test(NAME example_state COMMAND example_state WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_state_out)
set_tests_properties(example_state PROPERTIES FIXTURES_SETUP example_state_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_state_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_state_out/state.png
                   ${PROJECT_SOURCE_DIR}/docs/media/state.png)
  set_tests_properties(example_state_picture PROPERTIES FIXTURES_REQUIRED example_state_picture)
endif()

# The example of docs/repetition.md: it runs, and tests/for_each.cpp checks what it repeats.
add_executable(example_repeat ${PROJECT_SOURCE_DIR}/examples/repeat/main.cpp)
target_link_libraries(example_repeat PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_repeat COMMAND example_repeat)

# The example of docs/mounting.md: a tree in a variable, in a global, in memory set aside.
add_executable(example_mounting ${PROJECT_SOURCE_DIR}/examples/mounting/main.cpp)
target_link_libraries(example_mounting PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_mounting COMMAND example_mounting)

# Pages that follow a state: crui::shown and crui::when.
add_executable(example_pages ${PROJECT_SOURCE_DIR}/examples/pages/main.cpp)
target_link_libraries(example_pages PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_pages COMMAND example_pages)
# The example of docs/keeping-settings.md: one run sets, the next one finds what was set.
add_executable(example_keep ${PROJECT_SOURCE_DIR}/examples/keep/main.cpp)
target_link_libraries(example_keep PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
set(kept_settings ${CMAKE_CURRENT_BINARY_DIR}/example_keep_settings.txt)
add_test(NAME example_keep_none COMMAND ${CMAKE_COMMAND} -E rm -f ${kept_settings})
add_test(NAME example_keep COMMAND example_keep ${kept_settings})
add_test(NAME example_keep_again COMMAND example_keep ${kept_settings} again)
set_tests_properties(example_keep_none PROPERTIES FIXTURES_SETUP no_kept_settings)
set_tests_properties(example_keep PROPERTIES FIXTURES_REQUIRED no_kept_settings FIXTURES_SETUP kept_settings)
set_tests_properties(example_keep_again PROPERTIES FIXTURES_REQUIRED kept_settings)

# Screens with a history: go, replace, close, and the gesture that goes back.
add_executable(example_navigation ${PROJECT_SOURCE_DIR}/examples/navigation/main.cpp)
target_link_libraries(example_navigation PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_navigation COMMAND example_navigation)

# The example of docs/themes.md. Its pictures are the ones on the page.
add_executable(example_theme ${PROJECT_SOURCE_DIR}/examples/theme/main.cpp)
target_compile_options(example_theme PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/theme)
target_link_libraries(example_theme PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_theme_out)
add_test(NAME example_theme COMMAND example_theme WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_theme_out)
set_tests_properties(example_theme PROPERTIES FIXTURES_SETUP example_theme_pictures)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  foreach(look signal paper)
    add_test(NAME example_theme_picture_${look}
             COMMAND ${CMAKE_COMMAND} -E compare_files
                     ${CMAKE_CURRENT_BINARY_DIR}/example_theme_out/theme_${look}.png
                     ${PROJECT_SOURCE_DIR}/docs/media/theme-${look}.png)
    set_tests_properties(example_theme_picture_${look} PROPERTIES FIXTURES_REQUIRED example_theme_pictures)
  endforeach()
endif()

# The example of docs/looks.md. Its picture is the one on the page.
add_executable(example_looks ${PROJECT_SOURCE_DIR}/examples/looks/main.cpp)
target_compile_options(example_looks PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/looks
                       --embed-dir=${PROJECT_SOURCE_DIR}/site/media)
target_link_libraries(example_looks PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_looks_out)
add_test(NAME example_looks COMMAND example_looks WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_looks_out)
set_tests_properties(example_looks PROPERTIES FIXTURES_SETUP example_looks_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_looks_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files
                   ${CMAKE_CURRENT_BINARY_DIR}/example_looks_out/looks.png
                   ${PROJECT_SOURCE_DIR}/docs/media/looks.png)
  set_tests_properties(example_looks_picture PROPERTIES FIXTURES_REQUIRED example_looks_picture)
endif()

# The bouncing ball of examples/bounce: its motion on a stepped clock, and pictures at fixed times.
add_executable(example_bounce example_bounce.cpp)
target_include_directories(example_bounce PRIVATE ${PROJECT_SOURCE_DIR}/examples/bounce)
target_compile_options(example_bounce PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/bounce)
target_link_libraries(example_bounce PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_bounce COMMAND example_bounce)
set(bounce_times 300 420 730 1500 3000)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_bounce_out)
add_test(NAME example_bounce_shot COMMAND bounce_shot ${CMAKE_CURRENT_BINARY_DIR}/example_bounce_out ${bounce_times})
set_tests_properties(example_bounce_shot PROPERTIES FIXTURES_SETUP example_bounce_pictures)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  foreach(at IN LISTS bounce_times)
    add_test(NAME example_bounce_picture_${at}
             COMMAND ${CMAKE_COMMAND} -E compare_files
                     ${CMAKE_CURRENT_BINARY_DIR}/example_bounce_out/bounce_${at}.png
                     ${CMAKE_CURRENT_SOURCE_DIR}/ref/bounce_${at}.png)
    set_tests_properties(example_bounce_picture_${at} PROPERTIES FIXTURES_REQUIRED example_bounce_pictures)
  endforeach()
endif()

# The same screen with looks and with every value written out: the same pixels.
add_executable(looks_example looks_example.cpp)
target_compile_options(looks_example PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/looks
                       --embed-dir=${PROJECT_SOURCE_DIR}/site/media)
target_link_libraries(looks_example PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME looks_example COMMAND looks_example)

# The second example of docs/themes.md: Signal with its typefaces.
add_executable(example_signal_type ${PROJECT_SOURCE_DIR}/examples/signal_type/main.cpp)
target_link_libraries(example_signal_type PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_signal_type_out)
add_test(NAME example_signal_type COMMAND example_signal_type
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_signal_type_out)
set_tests_properties(example_signal_type PROPERTIES FIXTURES_SETUP example_signal_type_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_signal_type_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files
                   ${CMAKE_CURRENT_BINARY_DIR}/example_signal_type_out/signal_type.png
                   ${PROJECT_SOURCE_DIR}/docs/media/theme-signal-type.png)
  set_tests_properties(example_signal_type_picture PROPERTIES FIXTURES_REQUIRED example_signal_type_picture)
endif()

# The example of docs/images.md. Its picture is the one on the page.
add_executable(example_images ${PROJECT_SOURCE_DIR}/examples/images/main.cpp)
target_compile_options(example_images PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/images)
target_link_libraries(example_images PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_images_out)
add_test(NAME example_images COMMAND example_images WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_images_out)
set_tests_properties(example_images PROPERTIES FIXTURES_SETUP example_images_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_images_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_images_out/images.png
                   ${PROJECT_SOURCE_DIR}/docs/media/images.png)
  set_tests_properties(example_images_picture PROPERTIES FIXTURES_REQUIRED example_images_picture)
endif()

# The example of the run-time picture in docs/images.md. Its picture is the one on the page.
add_executable(example_pixels ${PROJECT_SOURCE_DIR}/examples/pixels/main.cpp)
target_link_libraries(example_pixels PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_pixels_out)
add_test(NAME example_pixels COMMAND example_pixels WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_pixels_out)
set_tests_properties(example_pixels PROPERTIES FIXTURES_SETUP example_pixels_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_pixels_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_pixels_out/pixels.png
                   ${PROJECT_SOURCE_DIR}/docs/media/pixels.png)
  set_tests_properties(example_pixels_picture PROPERTIES FIXTURES_REQUIRED example_pixels_picture)
endif()

# The example of a rule for the colours of a picture, in docs/images.md.
add_executable(example_color_rule ${PROJECT_SOURCE_DIR}/examples/color_rule/main.cpp)
target_compile_options(example_color_rule PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/color_rule)
target_link_libraries(example_color_rule PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_color_rule_out)
add_test(NAME example_color_rule COMMAND example_color_rule
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_color_rule_out)
set_tests_properties(example_color_rule PROPERTIES FIXTURES_SETUP example_color_rule_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_color_rule_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_color_rule_out/color_rule.png
                   ${PROJECT_SOURCE_DIR}/docs/media/color_rule.png)
  set_tests_properties(example_color_rule_picture PROPERTIES FIXTURES_REQUIRED example_color_rule_picture)
endif()

# The example of a sheet the program paints, in docs/images.md.
add_executable(example_painted ${PROJECT_SOURCE_DIR}/examples/painted/main.cpp)
target_link_libraries(example_painted PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_painted_out)
add_test(NAME example_painted COMMAND example_painted WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_painted_out)
set_tests_properties(example_painted PROPERTIES FIXTURES_SETUP example_painted_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_painted_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_painted_out/painted.png
                   ${PROJECT_SOURCE_DIR}/docs/media/painted.png)
  set_tests_properties(example_painted_picture PROPERTIES FIXTURES_REQUIRED example_painted_picture)
endif()

# The example of docs/images.md with each picture decoded in a file of its own: the same picture as example_images.
set(images_split_dir ${PROJECT_SOURCE_DIR}/examples/images_split)
add_executable(example_images_split ${images_split_dir}/main.cpp ${images_split_dir}/image_sky.cpp
                                    ${images_split_dir}/image_sun.cpp)
target_compile_options(example_images_split PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/images)
target_link_libraries(example_images_split PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_images_split_out)
add_test(NAME example_images_split COMMAND example_images_split
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_images_split_out)
set_tests_properties(example_images_split PROPERTIES FIXTURES_SETUP example_images_split_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")
  add_test(NAME example_images_split_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_images_split_out/images_split.png
                   ${PROJECT_SOURCE_DIR}/docs/media/images.png)
  set_tests_properties(example_images_split_picture PROPERTIES FIXTURES_REQUIRED example_images_split_picture)
endif()
# The build checks that every picture a program names has a file that defines it (tools/check_fonts.py).
add_test(NAME check_images_missing
         COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_fonts.py ${images_split_dir}/main.cpp
                 ${images_split_dir}/image_sky.cpp)
set_tests_properties(check_images_missing PROPERTIES PASS_REGULAR_EXPRESSION
                     "main.cpp:[0-9]+: the picture 'sun' has no file that defines it. Add image_sun.cpp")

# The example of docs/icons.md. Its picture is the one on the page.
add_executable(example_icons ${PROJECT_SOURCE_DIR}/examples/icons/main.cpp)
target_compile_options(example_icons PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/icons
                                             --embed-dir=${PROJECT_SOURCE_DIR}/site/media)
target_link_libraries(example_icons PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_icons_out)
add_test(NAME example_icons COMMAND example_icons WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_icons_out)
set_tests_properties(example_icons PROPERTIES FIXTURES_SETUP example_icons_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_icons_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_icons_out/icons.png
                   ${PROJECT_SOURCE_DIR}/docs/media/icons.png)
  set_tests_properties(example_icons_picture PROPERTIES FIXTURES_REQUIRED example_icons_picture)
endif()

# The second example of docs/fonts.md: a font drawn on the device.
add_executable(example_scaled_font ${PROJECT_SOURCE_DIR}/examples/scaled_font/main.cpp)
target_compile_options(example_scaled_font PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/fonts
                                                   --embed-dir=${PROJECT_SOURCE_DIR}/site/media)
target_link_libraries(example_scaled_font PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME example_scaled_font COMMAND example_scaled_font)

# The example of docs/themes.md: a display that follows a state.
add_executable(example_theme_follow ${PROJECT_SOURCE_DIR}/examples/theme_follow/main.cpp)
target_link_libraries(example_theme_follow PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_theme_follow_out)
add_test(NAME example_theme_follow COMMAND example_theme_follow WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_theme_follow_out)

# The example of docs/fonts.md. Its picture is the one on the page.
add_executable(example_fonts ${PROJECT_SOURCE_DIR}/examples/fonts/main.cpp)
target_compile_options(example_fonts PRIVATE --embed-dir=${PROJECT_SOURCE_DIR}/examples/fonts
                                             --embed-dir=${PROJECT_SOURCE_DIR}/site/media)
target_link_libraries(example_fonts PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_fonts_out)
add_test(NAME example_fonts COMMAND example_fonts WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_fonts_out)
set_tests_properties(example_fonts PROPERTIES FIXTURES_SETUP example_fonts_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_fonts_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_fonts_out/fonts.png
                   ${PROJECT_SOURCE_DIR}/docs/media/fonts.png)
  set_tests_properties(example_fonts_picture PROPERTIES FIXTURES_REQUIRED example_fonts_picture)
endif()

# The same screen with each font drawn in a file of its own (docs/fonts.md): its picture must be
# the one of the example above, pixel for pixel.
set(fonts_split_dir ${PROJECT_SOURCE_DIR}/examples/fonts_split)
add_executable(example_fonts_split ${fonts_split_dir}/main.cpp ${fonts_split_dir}/font_text_label.cpp
                                   ${fonts_split_dir}/font_text_title.cpp ${fonts_split_dir}/font_text_numeral.cpp)
target_compile_options(example_fonts_split PRIVATE --embed-dir=${fonts_split_dir} --embed-dir=${PROJECT_SOURCE_DIR}/site/media)
target_link_libraries(example_fonts_split PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_fonts_split_out)
add_test(NAME example_fonts_split COMMAND example_fonts_split WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/example_fonts_split_out)
set_tests_properties(example_fonts_split PROPERTIES FIXTURES_SETUP example_fonts_split_picture)
if(CPPREFLECTUI_LVGL_REF STREQUAL "v9.6.1")  # LVGL v10 may draw other pixels
  add_test(NAME example_fonts_split_picture
           COMMAND ${CMAKE_COMMAND} -E compare_files ${CMAKE_CURRENT_BINARY_DIR}/example_fonts_split_out/fonts_split.png
                   ${PROJECT_SOURCE_DIR}/docs/media/fonts.png)
  set_tests_properties(example_fonts_split_picture PROPERTIES FIXTURES_REQUIRED example_fonts_split_picture)
endif()

# The reference data: what reflection finds in the LVGL of this build, as JSON. The
# committed file must be what the program prints.
add_executable(lv_reference ${PROJECT_SOURCE_DIR}/tools/reference/reference.cpp)
target_link_libraries(lv_reference PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
# The document is one constant evaluation over every widget: 232 to 256 million steps with
# LVGL v9.6, 208 to 232 million with v10, where GCC's default is 33554432. This program
# alone gets a budget, at about twice its need, so that a change which makes it far more
# expensive still stops the build.
target_compile_options(lv_reference PRIVATE -fconstexpr-ops-limit=500000000)
# Not for the analyzer: this file is one long constant evaluation over every widget, and
# the analyzer on top of it needs more memory than a CI machine has. What runs is a loop
# that prints. A source file's options come last, after -fanalyzer.
set_source_files_properties(${PROJECT_SOURCE_DIR}/tools/reference/reference.cpp PROPERTIES COMPILE_OPTIONS -fno-analyzer)
# The v10 pin is a commit, which is no name for a file.
if(CPPREFLECTUI_LVGL_REF MATCHES "^v[0-9.]+$")
  set(CPPREFLECTUI_REFERENCE_FILE lvgl-${CPPREFLECTUI_LVGL_REF}.json)
else()
  set(CPPREFLECTUI_REFERENCE_FILE lvgl-v10-pin.json)
endif()
add_test(NAME reference_data
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:lv_reference>
                 -DEXPECTED=${PROJECT_SOURCE_DIR}/docs/reference/${CPPREFLECTUI_REFERENCE_FILE}
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_output.cmake)

# Which header declares each public name, by reflection: what tools/check_includes.py and
# docs/which-header.md read. The names are the same for both LVGL versions.
add_executable(lv_headers_reference ${PROJECT_SOURCE_DIR}/tools/reference/headers.cpp)
target_link_libraries(lv_headers_reference PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
# One constant evaluation over every name of CppReflectUI: 115 to 130 million steps, so a budget of its own
# at about twice that, as lv_reference has. Not for the analyzer: nothing in it runs.
set_source_files_properties(${PROJECT_SOURCE_DIR}/tools/reference/headers.cpp
                            PROPERTIES COMPILE_OPTIONS "-fno-analyzer;-fconstexpr-ops-limit=250000000")
add_test(NAME headers_data
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:lv_headers_reference>
                 -DEXPECTED=${PROJECT_SOURCE_DIR}/docs/reference/headers.json
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_output.cmake)

# The settings as data: every key of a settings file, and its JSON Schema, by reflection.
add_executable(lv_settings_reference ${PROJECT_SOURCE_DIR}/tools/reference/settings.cpp)
target_link_libraries(lv_settings_reference PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
add_test(NAME settings_reference
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:lv_settings_reference>
                 -DEXPECTED=${PROJECT_SOURCE_DIR}/docs/reference/settings.json
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_output.cmake)
add_test(NAME settings_schema
         COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:lv_settings_reference> -DARGUMENT=schema
                 -DEXPECTED=${PROJECT_SOURCE_DIR}/docs/reference/cppreflectui-settings.schema.json
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_output.cmake)

# The pages in docs/ show only code that these tests have built, and no C names.
# The examples name nothing of LVGL's C API either.
find_package(Python3 COMPONENTS Interpreter)
# The files that the nightly compile-cost run measures and that no test is (tools/metrics/probes.json).
# They are compiled only by the run, and are in the compile database for tools/compile_cost.py.
add_library(cost_probes OBJECT EXCLUDE_FROM_ALL
  ${PROJECT_SOURCE_DIR}/tools/probes/include_lv.cpp
  ${PROJECT_SOURCE_DIR}/tools/probes/one_label.cpp
  ${PROJECT_SOURCE_DIR}/tools/probes/ten_kinds.cpp
  ${PROJECT_SOURCE_DIR}/tools/probes/look_percent.cpp
  ${PROJECT_SOURCE_DIR}/examples/quick_start/main.cpp)
target_link_libraries(cost_probes PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
# The run-time probe of docs/research/visibility.md, run under Valgrind by the same job.
add_executable(visibility_probe EXCLUDE_FROM_ALL ${PROJECT_SOURCE_DIR}/tools/probes/visibility.cpp)
target_link_libraries(visibility_probe PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)

if(Python3_FOUND)
  add_test(NAME docs_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/docs.py check)
  # The outline of a guide, its messages tied to compile-fail tests, and its rules.
  add_test(NAME docs_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_docs.py)
  # What the site checks: what a page loads, what it says about itself to crawlers, its sitemap.
  add_test(NAME site_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_site.py)
  # The README follows the code: no old form, no C name, its links, and the facts it repeats.
  add_test(NAME readme_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_readme.py)
  add_test(NAME readme_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_readme.py)
  # The numbers the pages show come from tools/metrics/numbers.json and from a count (tools/page_numbers.py).
  add_test(NAME page_numbers_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_page_numbers.py)
  # The pages show the count of compile-fail tests that CMake registered: the call is deferred to the end of this
  # directory, so that it counts the tests added below it too.
  function(cppreflectui_page_numbers_check)
    get_property(registered GLOBAL PROPERTY CPPREFLECTUI_COMPILE_FAIL_TESTS)
    list(LENGTH registered count)
    add_test(NAME page_numbers_check
             COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/page_numbers.py check --compile-fail ${count})
  endfunction()
  cmake_language(DEFER CALL cppreflectui_page_numbers_check)
  # The hook that reminds an agent of the README before a commit of syntax or features.
  add_test(NAME readme_reminder_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_readme_reminder.py)
  # The rules of good code are data; the page "Writing good CppReflectUI code" is written from it.
  add_test(NAME rules_page COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/rules.py
                                   --check-page ${PROJECT_SOURCE_DIR}/docs/rules.md)
  add_test(NAME rules_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_rules.py)
  # An example names nothing of LVGL's C API.
  add_test(NAME examples_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_examples.py)
  # Every test and fuzz target includes the header of each name of CppReflectUI it uses
  # (docs/which-header.md); tools/check_examples.py holds the examples to their exact headers.
  file(GLOB_RECURSE cppreflectui_checked_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
       ${CMAKE_CURRENT_SOURCE_DIR}/*.hpp ${PROJECT_SOURCE_DIR}/fuzz/*.cpp)
  # These leave out a header on purpose: the compiler must name it (crui/detail/missing.hpp).
  list(FILTER cppreflectui_checked_sources EXCLUDE REGEX "/fail/missing_header_|/editor/missing_header.cpp$")
  add_test(NAME includes_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_includes.py
                                       ${cppreflectui_checked_sources})
  add_test(NAME includes_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_includes.py)
  add_test(NAME order_properties_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_order_properties.py)
  # The format of UI code (tools/format_ui.py, .clang-format). Its lever tests need clang-format, which
  # only the editor image has; they skip where it is missing, and the job editor runs them.
  add_test(NAME editor_format_ui COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_format_ui.py)
  add_test(NAME call_form_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_call_form.py)
  # The examples are in the format of the repository (tools/format_ui.py): where clang-format is found, which is
  # the editor image, a file that differs fails the job.
  find_program(CPPREFLECTUI_CLANG_FORMAT NAMES clang-format-21 clang-format-22 clang-format-23 clang-format)
  if(CPPREFLECTUI_CLANG_FORMAT)
    add_test(NAME editor_format_examples
             COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/format_ui.py --check ${PROJECT_SOURCE_DIR}/examples)
    set_tests_properties(editor_format_examples PROPERTIES ENVIRONMENT CLANG_FORMAT=${CPPREFLECTUI_CLANG_FORMAT})
  endif()
  # The build checks the includes of every file of a target that links CppReflectUI (cmake/check_includes.cmake):
  # the check of tests/smoke.cpp left its stamp.
  if(CPPREFLECTUI_CHECK_INCLUDES)
    # A program of its own that misses an include fails to build with the line, passes with
    # it, and checks nothing twice (tests/include_check/run.cmake).
    add_test(NAME include_check_build
             COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/include_check
                     -DLVGL=${lvgl_SOURCE_DIR} -DMP_UNITS=${mp-units_SOURCE_DIR} -DGENERATOR=${CMAKE_GENERATOR}
                     -DC_COMPILER=${CMAKE_C_COMPILER} -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/include_check/run.cmake)
    add_test(NAME includes_build_check
             COMMAND Python3::Interpreter -c "import pathlib, sys; sys.exit(0 if list(pathlib.Path(sys.argv[1]).glob('smoke.cpp.*.stamp')) else 1)"
                     ${CMAKE_BINARY_DIR}/cppreflectui_includes/smoke)
  endif()
  add_test(NAME which_header_page COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_includes.py
                                          --check-page ${PROJECT_SOURCE_DIR}/docs/which-header.md)
  # The token files of the Signal theme are written from the design system.
  add_test(NAME signal_tokens_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/signal_tokens.py --check)
  # The copy of Signal's design file, its record (version and hash) and the written files agree.
  add_test(NAME signal_sync_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/signal_sync.py)
  add_test(NAME signal_sync_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_signal_sync.py)
  # The migration table of the status page is written from docs/migration/coverage.json.
  add_test(NAME migration_matrix COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/migration_matrix.py --check)
  add_test(NAME migration_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_migration_matrix.py)
  add_test(NAME design_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_design_tools.py)
  # The pictures and the token excerpts of site/design.html are written from the token files.
  add_test(NAME design_page COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/design_page.py --check)
  add_test(NAME design_page_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_design_page.py)
  # The colour pairs of site/style.css against WCAG 2.2 AA, in both themes (check_site.py runs it too).
  add_test(NAME site_contrast COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_contrast.py)
  add_test(NAME site_contrast_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_contrast.py)
  # The roadmap of the status page and of docs/contributing.md is written from docs/roadmap.json.
  add_test(NAME roadmap_page COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/roadmap.py --check)
  add_test(NAME roadmap_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_roadmap.py)
  # The sign-off of every commit of a pull request (tools/check_dco.py, run by .github/workflows/dco.yml).
  add_test(NAME dco_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_dco.py)
  # No job of CI restores the compiler cache of another (.github/actions/setup).
  add_test(NAME ci_cache_keys COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_cache_keys.py)
  add_test(NAME ci_cache_keys_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_cache_keys.py)
  # Every component group of the looks example's token file is named by a crui::look in its source:
  # a group that nothing uses (a typo, a look that went unused) fails the test and is listed.
  add_test(NAME look_groups_example
           COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/look_groups.py
                   ${PROJECT_SOURCE_DIR}/examples/looks/tokens.json ${PROJECT_SOURCE_DIR}/examples/looks/screen.hpp
                   --reference ${PROJECT_SOURCE_DIR}/docs/reference/${CPPREFLECTUI_REFERENCE_FILE})
  add_test(NAME look_groups_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_look_groups.py)
  add_test(NAME stack_budget_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_stack_budget.py)
  add_test(NAME resource_report_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_resource_report.py)
  # No header does compile-time work where it is read (CLAUDE.md, the two rules on namespace scope).
  add_test(NAME eager_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_eager.py)
  add_test(NAME eager_check_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_eager.py)
  # The word counts that docs/looks.md states are those of the code it shows.
  add_test(NAME looks_words COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/code_words.py
                                    --check ${PROJECT_SOURCE_DIR}/docs/looks.md)
  # A regular expression of a test is one text: CTest splits it at an unescaped ';' and accepts any part.
  # The messages that the compile-fail tests pin can be read back (the documentation quotes them), and the tool is tested.
  add_test(NAME compile_fail_messages COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/compile_fail_messages.py ${CMAKE_BINARY_DIR} ${CMAKE_CTEST_COMMAND})
  add_test(NAME compile_fail_messages_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_compile_fail_messages.py)
  # How a text becomes the regular expression of a compile-fail test.
  add_test(NAME compile_fail_regex COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail_regex.cmake)
  add_test(NAME ctest_regex_lists COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_regex_lists.py ${CMAKE_BINARY_DIR} ${CMAKE_CTEST_COMMAND})
  add_test(NAME ctest_regex_lists_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_regex_lists.py)
  # The compile cost report: its parsing and rewriting, and one real file when the build is configured.
  add_test(NAME compile_report_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_compile_report.py)
  # The nightly compile-cost measure: its parsing, the judging of a night and the trend page.
  add_test(NAME compile_cost_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_compile_cost.py)
  # The wait of the browser check for Chrome's page. It needs Node, which the image of the pull
  # request run lacks: the nightly job web-browser runs the same file.
  find_program(CPPREFLECTUI_NODE node)
  if(CPPREFLECTUI_NODE)
    add_test(NAME drive_chrome_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_drive_chrome.py)
  endif()
  # The nightly mutation run: which headers it mutates, its time budget and its summary.
  add_test(NAME mutation_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_mutation.py)
  # The nightly issues: one open issue for each kind, found by its marker, commented on, opened or closed.
  add_test(NAME nightly_issue_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_nightly_issue.py)
  # The longest symbol of that object file stays under a budget that no picture's pixels could fit in.
  set(CPPREFLECTUI_SYMBOL_BUDGET 4096)
  add_test(NAME image_symbols COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_symbols.py
                                      --budget ${CPPREFLECTUI_SYMBOL_BUDGET} $<TARGET_OBJECTS:image_symbols>)
  add_test(NAME page_symbols COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_symbols.py
                                     --absent kept_out $<TARGET_OBJECTS:page_symbols>)
  add_test(NAME token_symbols COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_symbols.py
                                      --absent kept_out $<TARGET_OBJECTS:token_symbols>)
  add_test(NAME symbols_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_symbols.py)
  add_test(NAME icons_names_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_icons_names.py)
  add_test(NAME scenario_report_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_scenario_report.py)
  # A report that was given the scenarios' screenshots says which picture is not there, and fails.
  cppreflectui_scenario_report(scenario_report_lost_picture
                               RUNS ${CMAKE_CURRENT_SOURCE_DIR}/data/scenario_runs/lost_picture
                               SCREENSHOTS ${CMAKE_CURRENT_BINARY_DIR}/scenario_report_lost/screenshots
                               OUT ${CMAKE_CURRENT_BINARY_DIR}/scenario_report_lost AFTER scenario_report_tools)
  set_tests_properties(scenario_report_lost_picture
                       PROPERTIES PASS_REGULAR_EXPRESSION "lost_picture, picture 1 is not in ")
  # The states of a program's cases, from its features and its runs (tools/features.py).
  add_test(NAME features_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_features.py)
  # The cases a hand checks on a board, and the record of each check (tools/hand_checks.py).
  add_test(NAME hand_checks_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_hand_checks.py)
  add_test(NAME manual_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_manual.py)
  add_test(NAME scenario_film_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_scenario_film.py)
  add_test(NAME section_budget_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_section_budget.py)
  add_test(NAME board_screen_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_board_screen.py)
  add_test(NAME board_soak_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_board_soak.py)
  add_test(NAME board_music_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_board_music.py)
  add_test(NAME board_calendar_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_board_calendar.py)
  # The rewrite of token files from the forms before the Design Tokens Format 2025.10.
  add_test(NAME tokens_fix_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_dtcg_fix.py)
  # Every token file against the official Design Tokens Format schemas (needs the jsonschema package, which the CI image has).
  execute_process(COMMAND ${Python3_EXECUTABLE} -c "import jsonschema" RESULT_VARIABLE cppreflectui_jsonschema_missing OUTPUT_QUIET ERROR_QUIET)
  if(cppreflectui_jsonschema_missing)
    message(STATUS "tests: tokens_check, tokens_tools and settings_check are skipped: the Python package jsonschema is missing")
  else()
    add_test(NAME tokens_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_tokens.py)
    add_test(NAME tokens_tools COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/test_check_tokens.py)
    # The settings files against their schema, and the keys the setup skill names.
    add_test(NAME settings_check COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/tools/check_settings.py)
  endif()
endif()

# The fuzz target for runtime documents is also an ordinary program. Building it
# here keeps it compiling, and replaying its corpus under every preset (including
# the sanitizers) turns each input a fuzzer ever found into a regression test.
add_executable(fuzz_runtime_document ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/runtime_document.cpp)
target_link_libraries(fuzz_runtime_document PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(GLOB CPPREFLECTUI_DOCUMENT_CORPUS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/corpus/document/*)
foreach(input ${CPPREFLECTUI_DOCUMENT_CORPUS})
  get_filename_component(name ${input} NAME)
  add_test(NAME fuzz_corpus_document_${name} COMMAND fuzz_runtime_document ${input})
endforeach()

# The JSON reader's libFuzzer target, built here with a plain main so that its
# corpus (including every input that once crashed it) is replayed under every preset.
add_executable(fuzz_json_replay ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/json_reader.cpp
                                ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/replay_main.cpp)
target_link_libraries(fuzz_json_replay PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(GLOB CPPREFLECTUI_JSON_CORPUS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/corpus/json/*)
add_test(NAME fuzz_corpus_json COMMAND fuzz_json_replay ${CPPREFLECTUI_JSON_CORPUS})

# The MCP message handler takes whatever a client sends. Its fuzz target replays
# its corpus here in the same way.
add_executable(fuzz_mcp_message ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/mcp_message.cpp)
target_link_libraries(fuzz_mcp_message PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(GLOB CPPREFLECTUI_MCP_CORPUS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/corpus/mcp/*)
foreach(input ${CPPREFLECTUI_MCP_CORPUS})
  get_filename_component(name ${input} NAME)
  add_test(NAME fuzz_corpus_mcp_${name} COMMAND fuzz_mcp_message ${input})
endforeach()

# The stream serve() reads may be any bytes, a line without end among them. Its fuzz
# target replays its corpus here in the same way.
add_executable(fuzz_mcp_stream ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/mcp_stream.cpp)
target_link_libraries(fuzz_mcp_stream PRIVATE cppreflectui::cppreflectui cppreflectui_warnings)
file(GLOB CPPREFLECTUI_STREAM_CORPUS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../fuzz/corpus/stream/*)
foreach(input ${CPPREFLECTUI_STREAM_CORPUS})
  get_filename_component(name ${input} NAME)
  add_test(NAME fuzz_corpus_stream_${name} COMMAND fuzz_mcp_stream ${input})
endforeach()

# ---- editor support (tools/editor, cmake/editor.cmake) -----------------------------
#
# The stubs that let clangd read CppReflectUI code must say what the real headers say.
# editor/api_uses.cpp uses every public name once. GCC compiles it here with the real
# headers; Clang reads it below with the stubs.
add_library(editor_api_uses OBJECT editor/api_uses.cpp)
target_compile_options(editor_api_uses PRIVATE --embed-dir=${CMAKE_CURRENT_SOURCE_DIR}/editor)
target_link_libraries(editor_api_uses PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)

# The public names, listed by reflection.
add_executable(lv_names ${PROJECT_SOURCE_DIR}/tools/editor/names.cpp)
target_link_libraries(lv_names PRIVATE cppreflectui::cppreflectui cppreflectui_warnings cppreflectui_test_data)
# Neither file is for the analyzer: nothing in them runs. See lv_reference above.
set_source_files_properties(editor/api_uses.cpp ${PROJECT_SOURCE_DIR}/tools/editor/names.cpp
                            PROPERTIES COMPILE_OPTIONS -fno-analyzer)

# Files that only Clang reads, with the stubs. They are never built: a target gives
# each one a line in compile_commands.json, which tools/editor/check.py takes its flags from.
add_library(editor_clang_only OBJECT EXCLUDE_FROM_ALL
            editor/wrong_enumerator.cpp editor/unknown_member.cpp editor/wrong_widget.cpp editor/wrong_look.cpp
            editor/missing_header.cpp editor/wrong_drag.cpp
            editor/tokens_by_bytes.cpp ${CMAKE_CURRENT_BINARY_DIR}/editor/names_declared.cpp)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/editor/names_declared.cpp PROPERTIES GENERATED TRUE)
target_compile_options(editor_clang_only PRIVATE --embed-dir=${CMAKE_CURRENT_BINARY_DIR}/editor)
target_link_libraries(editor_clang_only PRIVATE cppreflectui::cppreflectui cppreflectui_test_data)
set_target_properties(editor_api_uses editor_clang_only PROPERTIES EXPORT_COMPILE_COMMANDS ON)
configure_file(data/tokens.json ${CMAKE_CURRENT_BINARY_DIR}/editor/unseen_tokens.json COPYONLY)

# A Clang that can read the stubs: version 21 or newer, and not Apple's, whose numbers
# mean something else. Clang 19 reads the stubs, but not mp-units 2.5.0, which the
# quick start includes. Clang 20 was not tried.
function(cppreflectui_find_clang result names)
  find_program(${result} NAMES ${names} HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
  if(${result})
    execute_process(COMMAND ${${result}} --version OUTPUT_VARIABLE said ERROR_QUIET)
    if(said MATCHES "Apple" OR NOT said MATCHES "version ([0-9]+)" OR CMAKE_MATCH_1 LESS 21)
      set(${result} ${result}-NOTFOUND CACHE FILEPATH "" FORCE)
    endif()
  endif()
endfunction()

if(Python3_FOUND)
  set(CPPREFLECTUI_EDITOR ${PROJECT_SOURCE_DIR}/tools/editor)
  set(CPPREFLECTUI_EDITOR_STUBS ${CMAKE_CURRENT_BINARY_DIR}/editor/stubs)
  add_test(NAME editor_tools COMMAND Python3::Interpreter ${CPPREFLECTUI_EDITOR}/test_editor.py)
  # Every public name is declared in the stubs and used in editor/api_uses.cpp. It also
  # writes the file that names them all, for editor_names_declared.
  add_test(NAME editor_names
           COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:lv_names> -DPYTHON=${Python3_EXECUTABLE}
                   -DINVENTORY=${CPPREFLECTUI_EDITOR}/inventory.py
                   -DUSING=${CMAKE_CURRENT_BINARY_DIR}/editor/names_declared.cpp
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/editor/names_test.cmake)
  set_tests_properties(editor_names PROPERTIES FIXTURES_SETUP editor_names)

  cppreflectui_find_clang(CPPREFLECTUI_CLANGXX "clang++;clang++-23;clang++-22;clang++-21")
  cppreflectui_find_clang(CPPREFLECTUI_CLANGD "clangd;clangd-23;clangd-22;clangd-21")
  if(NOT CPPREFLECTUI_CLANGXX)
    message(STATUS "CppReflectUI: no clang++ of version 21 or newer: the editor_* tests that read the stubs are left out")
  else()
    add_test(NAME editor_stubs
             COMMAND Python3::Interpreter ${CPPREFLECTUI_EDITOR}/generate.py
                     --reference ${PROJECT_SOURCE_DIR}/docs/reference/${CPPREFLECTUI_REFERENCE_FILE}
                     --out ${CPPREFLECTUI_EDITOR_STUBS} --real-include ${PROJECT_SOURCE_DIR}/include
                     --scan ${PROJECT_SOURCE_DIR}/examples --scan ${CMAKE_CURRENT_SOURCE_DIR}/editor
                     --tokens ${CMAKE_CURRENT_SOURCE_DIR}/data/tokens.json ${CMAKE_CURRENT_SOURCE_DIR}/data/over_project.json
                             ${CMAKE_CURRENT_SOURCE_DIR}/data/signal_over.json)
    set_tests_properties(editor_stubs PROPERTIES FIXTURES_SETUP editor_stubs)
    set(CPPREFLECTUI_EDITOR_CHECK Python3::Interpreter ${CPPREFLECTUI_EDITOR}/check.py --clang ${CPPREFLECTUI_CLANGXX}
                            --commands ${CMAKE_BINARY_DIR}/compile_commands.json --stubs ${CPPREFLECTUI_EDITOR_STUBS})
    # Every example, and every file a page of the documentation shows, reads without an
    # error. The quick start and the slice are projects of their own: they borrow flags.
    add_test(NAME editor_examples
             COMMAND ${CPPREFLECTUI_EDITOR_CHECK} --like ${PROJECT_SOURCE_DIR}/examples/lvgl/get_started/slider.cpp
                     --examples ${PROJECT_SOURCE_DIR}/examples --docs ${PROJECT_SOURCE_DIR}/docs)
    add_test(NAME editor_api_uses COMMAND ${CPPREFLECTUI_EDITOR_CHECK} ${CMAKE_CURRENT_SOURCE_DIR}/editor/api_uses.cpp)
    add_test(NAME editor_names_declared
             COMMAND ${CPPREFLECTUI_EDITOR_CHECK} ${CMAKE_CURRENT_BINARY_DIR}/editor/names_declared.cpp)
    add_test(NAME editor_tokens_by_bytes
             COMMAND ${CPPREFLECTUI_EDITOR_CHECK} ${CMAKE_CURRENT_SOURCE_DIR}/editor/tokens_by_bytes.cpp)
    # Mistakes are marked on the line they are written on.
    foreach(case wrong_enumerator unknown_member wrong_widget wrong_look wrong_drag missing_header)
      add_test(NAME editor_${case}
               COMMAND ${CPPREFLECTUI_EDITOR_CHECK} --verify ${CMAKE_CURRENT_SOURCE_DIR}/editor/${case}.cpp)
    endforeach()
    set_tests_properties(editor_examples editor_api_uses editor_names_declared editor_tokens_by_bytes
                         editor_wrong_enumerator editor_unknown_member editor_wrong_widget editor_wrong_look
                         editor_missing_header editor_wrong_drag
                         PROPERTIES FIXTURES_REQUIRED editor_stubs)
    set_property(TEST editor_names_declared APPEND PROPERTY FIXTURES_REQUIRED editor_names)
  endif()

  # A project turns editor support on with one line, and clangd then reads it. The
  # project is configured, not built. CPPREFLECTUI_CLANGD may be empty: then clangd is not run.
  if(NOT CPPREFLECTUI_SANITIZE AND NOT CPPREFLECTUI_ANALYZE AND NOT CPPREFLECTUI_COVERAGE)
    string(JOIN "\;" CPPREFLECTUI_CONSUMER_OPTIONS
           -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
           -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} -DCPPREFLECTUI_LVGL_REF=${CPPREFLECTUI_LVGL_REF}
           -DFETCHCONTENT_SOURCE_DIR_CPPREFLECTUI=${PROJECT_SOURCE_DIR}
           -DFETCHCONTENT_SOURCE_DIR_LVGL=${lvgl_SOURCE_DIR}
           -DFETCHCONTENT_SOURCE_DIR_MP-UNITS=${mp-units_SOURCE_DIR})
    set(CPPREFLECTUI_CONSUMER_CLANGD)
    if(CPPREFLECTUI_CLANGD)
      set(CPPREFLECTUI_CONSUMER_CLANGD -DCLANGD=${CPPREFLECTUI_CLANGD})
    endif()
    add_test(NAME editor_support
             COMMAND ${CMAKE_COMMAND} -DSOURCE=${PROJECT_SOURCE_DIR} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/editor/consumer
                     -DGENERATOR=${CMAKE_GENERATOR} -DOPTIONS=${CPPREFLECTUI_CONSUMER_OPTIONS} ${CPPREFLECTUI_CONSUMER_CLANGD}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/editor/consumer_test.cmake)
    set_tests_properties(editor_support PROPERTIES TIMEOUT 600)
    # clangd's background index names the header of a name that a file misses. Indexing CppReflectUI
    # takes minutes, so the test runs every night (ctest -L nightly) and the pull request run
    # leaves it out (-LE nightly).
    if(CPPREFLECTUI_CLANGD)
      add_test(NAME editor_quick_fix
               COMMAND ${CMAKE_COMMAND} -DSOURCE=${PROJECT_SOURCE_DIR} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/editor/quick_fix
                       -DGENERATOR=${CMAKE_GENERATOR} -DOPTIONS=${CPPREFLECTUI_CONSUMER_OPTIONS} -DCLANGD=${CPPREFLECTUI_CLANGD}
                       -DPYTHON=${Python3_EXECUTABLE} -P ${CMAKE_CURRENT_SOURCE_DIR}/editor/quick_fix_test.cmake)
      set_tests_properties(editor_quick_fix PROPERTIES TIMEOUT 1800 LABELS nightly)
    endif()
  endif()
endif()

# Lists of options: see tests/options.cpp.
cppreflectui_compile_fail_message(options_empty_item constexpr "crui: option 2 of the list is empty. LVGL takes the options as one text separated by line breaks, and an empty one would show as a blank row.")
cppreflectui_compile_fail_message(options_line_break constexpr "crui: option 2 of the list, \"75%\\n50%\", holds a line break. The list is the separator: write each option as an item, .options = {\"100%\", \"75%\", \"50%\"}, not \"100%\\n75%\\n50%\".")
cppreflectui_compile_fail_message(options_but_other_enum static_assert "crui: crui::but in crui::options_of names enumerators of the enum given to crui::options_of: crui::options_of<quality, crui::but<quality::draft>>.")
cppreflectui_compile_fail_message(options_but_all constexpr "crui: crui::options_of<quality> has no option left. Every enumerator is left out by crui::but, or the enum has none.")
cppreflectui_compile_fail_message(options_not_an_enum static_assert "crui: crui::options_of<E> takes an enum, one option for each of its enumerators.")
cppreflectui_compile_fail_message(options_other_enum constexpr "crui: .selected follows a state of sheet, and the options come from quality. A state follows the choice of the options of its own enum: use .options = crui::options_of<sheet>.")
cppreflectui_compile_fail_message(options_plain_list constexpr "crui: .selected follows a state of sheet, and the options of this widget do not come from that enum. Give the widget .options = crui::options_of<sheet>, or bind a state that holds the index.")
cppreflectui_compile_fail_message(options_enum_state_elsewhere static_assert "crui: a state of an enum follows only the choice of a dropdown or a roller: .selected = crui::bind(state), beside .options = crui::options_of<the same enum>.")
cppreflectui_compile_fail_message(options_roller_without_mode static_assert "crui: wrong value for this property. It takes a list of options ({\"100%\", \"75%\", \"50%\"}, or crui::options_of<an enum>), or a text with a line break between the options, then the name of an LVGL value in quotes, such as \"center\". You gave a text, a text, a text. The property takes 2 values in braces, and this has 3.")
cppreflectui_compile_fail_message(options_roller_two_texts constexpr "crui: roller_mode has no value 'Tue'. Its values: normal, infinite.")
cppreflectui_compile_fail_message(options_row_enum static_assert "crui: a field of a row that holds an enum cannot follow a whole number. The choice of options follows a state of the enum: .selected = crui::bind(state).")

# crui::look: every mistake in a look is a compile error that says what is valid.
cppreflectui_compile_fail_message(look_unknown_group constexpr "crui: the look 'queue.crad' has no group 'crad' in 'queue'. The groups there: card, details. Did you mean 'card'?")
cppreflectui_compile_fail_message(look_unknown_root constexpr "crui: the look 'tile-pritn' has no group 'tile-pritn' in the token file. The groups there: <<names>>. Did you mean 'tile_print'?")
cppreflectui_compile_fail_message(look_entry_no_property constexpr "crui: the look entry 'colour' of 'typo' fits no style property. Nearest style properties: <<names>>. A shadow, border, transition or typography token may have any name; anything else is named for its property.")
cppreflectui_compile_fail_message(look_wrong_type constexpr "crui: the look entry 'radius' of 'wrongtype' is a color, but the style property 'radius' takes a dimension (such as 8px). Change the entry's \$type or its value in the token file.")
cppreflectui_compile_fail_message(look_bad_enumerator constexpr "crui: text_align has no value 'centre'. Its values: auto, left, center, right.")
cppreflectui_compile_fail_message(look_size_one_value constexpr "crui: the look entry 'size' of 'sizeone' sets several properties from several values, and a token holds one. Write each of them: width and height.")
cppreflectui_compile_fail_message(look_font_for_color constexpr "crui: the look entry 'text_color' of 'font_for_color' is a typography, but the style property 'text_color' takes a color. Change the entry's \$type or its value in the token file.")
cppreflectui_compile_fail_message(look_group_not_layer constexpr "crui: in the look 'layered' the group 'cheked' is neither a part nor a state. Did you mean 'checked'? A group nested in a look is a layer: a part (main, scrollbar, indicator, knob, selected, items, cursor, custom_first) or a state (default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4). A variant of a look is a sibling group, 'a-cheked' beside 'a', used as crui::look<\"a a-cheked\">.")
cppreflectui_compile_fail_message(look_group_in_layer constexpr "crui: in the look 'layeredin' the group 'extra' is neither a part nor a state. A group nested in a look is a layer: a part (main, scrollbar, indicator, knob, selected, items, cursor, custom_first) or a state (default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4). A variant of a look is a sibling group, 'a-extra' beside 'a', used as crui::look<\"a a-extra\">.")
cppreflectui_compile_fail_message(look_names_a_token constexpr "crui: the look 'tile.radius' names a token, not a group: 'tile.radius' holds one value. A look is a group of tokens, written crui::look<\"tile\">, and the style property is its entry 'radius'.")
cppreflectui_compile_fail_message(look_empty constexpr "crui: crui::look<\"  \"> names no look. Write the path of a group of the token file: crui::look<\"queue.card\">. The groups there: <<names>>.")
cppreflectui_compile_fail_message(look_layer_far_typo constexpr "crui: in the look 'layerfar' the group 'chekd' is neither a part nor a state. Did you mean 'checked'? A group nested in a look is a layer: a part (main, scrollbar, indicator, knob, selected, items, cursor, custom_first) or a state (default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4). A variant of a look is a sibling group, 'a-chekd' beside 'a', used as crui::look<\"a a-chekd\">.")
cppreflectui_compile_fail_message(look_unknown_group_close constexpr "crui: the look 'queue.cardd' has no group 'cardd' in 'queue'. The groups there: card, details. Did you mean 'card'?")
cppreflectui_compile_fail_message(look_layer_part_typo constexpr "crui: in the look 'layerpart' the group 'scrolbar' is neither a part nor a state. Did you mean 'scrollbar'? A group nested in a look is a layer: a part (main, scrollbar, indicator, knob, selected, items, cursor, custom_first) or a state (default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4). A variant of a look is a sibling group, 'a-scrolbar' beside 'a', used as crui::look<\"a a-scrolbar\">.")
cppreflectui_compile_fail_message(look_layer_any_typo constexpr "crui: in the look 'layerany' the group 'anyy' is neither a part nor a state. A group nested in a look is a layer: a part (main, scrollbar, indicator, knob, selected, items, cursor, custom_first) or a state (default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4). A variant of a look is a sibling group, 'a-anyy' beside 'a', used as crui::look<\"a a-anyy\">.")
cppreflectui_compile_fail_message(look_layer_state_typo constexpr "crui: in the look 'layeralt' the group 'alte' is neither a part nor a state. Did you mean 'alt'? A group nested in a look is a layer: a part (main, scrollbar, indicator, knob, selected, items, cursor, custom_first) or a state (default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4). A variant of a look is a sibling group, 'a-alte' beside 'a', used as crui::look<\"a a-alte\">.")
cppreflectui_compile_fail_message(look_layer_keyword_typo constexpr "crui: in the look 'layerkeyword' the group 'defaultx' is neither a part nor a state. Did you mean 'default'? A group nested in a look is a layer: a part (main, scrollbar, indicator, knob, selected, items, cursor, custom_first) or a state (default, alt, checked, focused, focus_key, edited, hovered, pressed, scrolled, disabled, user_1, user_2, user_3, user_4). A variant of a look is a sibling group, 'a-defaultx' beside 'a', used as crui::look<\"a a-defaultx\">.")
cppreflectui_compile_fail_message(look_several_values_not_size constexpr "crui: the look entry 'enabled' of 'enabledone' sets several properties from several values, and a token holds one. Write each of them: see crui::style.")
cppreflectui_compile_fail_message(look_ext_lone_percent constexpr "crui: the \$extensions entry 'width' of 'lonepercent' is the text '%', and the style property 'width' takes a dimension (such as 8px). \$extensions holds LVGL values by name and sizes in percent: write this one as a token, with its \$type.")
cppreflectui_compile_fail_message(font_of_unknown_root constexpr "crui: the font 'txt.label' has no name 'txt' in the token file. The names there: <<names>>. Did you mean 'text'?")
cppreflectui_compile_fail_message(font_of_through_a_token constexpr "crui: the font 'text.label.big' goes through 'text.label', which is a token and holds no group.")
cppreflectui_compile_fail_message(look_empty_name constexpr "crui: the look 'tile..print' has an empty name between its dots. Write crui::look<\"queue.card\">.")
# crui::font_of and crui::draw: a font named in a file of its own is checked against the token file.
cppreflectui_compile_fail_message(font_of_unknown_name constexpr "crui: the font 'text.lable' has no name 'lable' in 'text'. The names there: label, small. Did you mean 'label'?")
cppreflectui_compile_fail_message(font_of_not_typography constexpr "crui: the font 'color.blue' names a color, not a typography token. A font comes from a typography token: crui::font_of<\"text.title\">.")
cppreflectui_compile_fail_message(font_of_no_design static_assert "crui: no design is registered for crui::font_of. Name the token file once, in a header that every file includes: constexpr auto tok = crui::tokens<tokens_json>; template <> inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};")
cppreflectui_compile_fail_message(font_draw_unknown_name constexpr "crui: the font 'text.title' has no name 'title' in 'text'. The names there: label, small.")
cppreflectui_compile_fail_message(signal_fonts_and_type static_assert "crui: crui/signal_type.hpp and crui/signal_fonts.hpp both give Signal's fonts, one drawn in each file and one linked. Include one of them.")
cppreflectui_compile_fail_message(signal_type_and_fonts static_assert "crui: crui/signal_fonts.hpp and crui/signal_type.hpp both give Signal's fonts, one linked and one drawn in each file. Include one of them.")
cppreflectui_compile_fail_message(look_no_design static_assert "crui: no design is registered for crui::look. Name the token file once, before the first look, in a header that every file includes: constexpr auto tok = crui::tokens<tokens_json>; template <> inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok}; If you did name it, the naming comes after a look that has already read the design: move it above every crui::look, as crui::cfg must come first.")
cppreflectui_compile_fail_message(look_design_too_late static_assert "crui: no design is registered for crui::look. Name the token file once, before the first look, in a header that every file includes: constexpr auto tok = crui::tokens<tokens_json>; template <> inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok}; If you did name it, the naming comes after a look that has already read the design: move it above every crui::look, as crui::cfg must come first.")
cppreflectui_compile_fail_message(look_string_token constexpr "crui: the look entry 'flex_flow' of 'stringtoken' is a string token, and a string is no standard value for the style property 'flex_flow', which takes a string that names an LVGL value. An LVGL value by name (\"flex_flow\": \"row\") goes in \"\$extensions\": {\"io.github.cppreflectui\": {...}} of the group.")
cppreflectui_compile_fail_message(look_percent_value constexpr "crui: the look entry 'width' of 'percentvalue' is a percentage, and Design Tokens Format 2025.10 has no percentage. Write a size in pixels as the \$value, for design tools, and the percentage in \"\$extensions\": {\"io.github.cppreflectui\": {\"width\": \"50%\"}} of the group.")
cppreflectui_compile_fail_message(look_extends constexpr "crui: the group of the look 'extends' has \"\$extends\", which Design Tokens Format 2025.10 has and CppReflectUI does not read yet. Write the entries of the group out, or use the sibling groups of a variant: crui::look<\"a a-b\">.")
cppreflectui_compile_fail_message(look_ext_unknown_property constexpr "crui: the \$extensions entry 'colour' of 'extunknown' fits no style property. Nearest style properties: <<names>>.")
cppreflectui_compile_fail_message(look_ext_percent_property constexpr "crui: the \$extensions entry 'pad_all' of 'extpad' is a percentage, and LVGL takes one for width, height, min_width, min_height, max_width, max_height, x, y, transform_width, transform_height, translate_x, translate_y only.")
cppreflectui_compile_fail_message(look_ext_text constexpr "crui: the \$extensions entry 'radius' of 'exttext' is the text 'big', and the style property 'radius' takes a dimension (such as 8px). \$extensions holds LVGL values by name and sizes in percent: write this one as a token, with its \$type.")
cppreflectui_compile_fail_message(look_ext_percent_digits constexpr "crui: the \$extensions entry 'width' of 'extpercent' is '5x%', and a percentage is written as whole digits and %, such as \"50%\".")
cppreflectui_compile_fail_message(look_alpha_wrong_kind constexpr "crui: the look entry 'radius' of 'alpharadius' is a color with an alpha, but the style property 'radius' takes a dimension (such as 8px). Change the entry's \$type or its value in the token file.")
cppreflectui_compile_fail_message(look_ext_not_string constexpr "crui: design tokens: the value of 'width' in \$extensions 'io.github.cppreflectui' is not a string. Write an LVGL value by its name (\"flex_flow\": \"row\") or a size in percent (\"width\": \"50%\")")

# A name of an opt-in header used with crui/crui.hpp alone names its header (crui/detail/missing.hpp).
cppreflectui_compile_fail(missing_header_list "crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>")
cppreflectui_compile_fail(missing_header_each "crui::each is in <crui/list.hpp>: add #include <crui/list.hpp>")
cppreflectui_compile_fail(missing_header_each_visible "crui::each_visible is in <crui/list.hpp>: add #include <crui/list.hpp>")
cppreflectui_compile_fail(missing_header_for_each "crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>")
cppreflectui_compile_fail(missing_header_for_each_items "crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>")
cppreflectui_compile_fail(missing_header_for_each_field "crui::for_each_field is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>")
cppreflectui_compile_fail(missing_header_theme "crui::theme is in <crui/theme.hpp>: add #include <crui/theme.hpp>")
cppreflectui_compile_fail(missing_header_look "crui::look is in <crui/look.hpp>: add #include <crui/look.hpp>")
cppreflectui_compile_fail(missing_header_mode_look "crui::mode_look is in <crui/mode_look.hpp>: add #include <crui/mode_look.hpp>")
cppreflectui_compile_fail_message(mode_look_shape_property constexpr "crui: the mode look 'tile' has another shape in the design 'dark_design' than in 'day_design': the property 'border_width' is set in the first design only. Both token files hold the group with the same entries, as the themes of crui::display::follow have one shape.")
cppreflectui_compile_fail_message(mode_look_shape_layer constexpr "crui: the mode look 'tile' has another shape in the design 'dark_design' than in 'day_design': it has 0 layer(s) (a part or a state), the first design has 1. Both token files hold the group with the same entries, as the themes of crui::display::follow have one shape.")
cppreflectui_compile_fail_message(mode_look_shape_property_other constexpr "crui: the mode look 'tile' has another shape in the design 'dark_design' than in 'day_design': the property 'border_width' is set in this design only. Both token files hold the group with the same entries, as the themes of crui::display::follow have one shape.")
cppreflectui_compile_fail_message(mode_look_shape_layer_more constexpr "crui: the mode look 'tile' has another shape in the design 'dark_design' than in 'day_design': it has 1 layer(s) (a part or a state), the first design has 0. Both token files hold the group with the same entries, as the themes of crui::display::follow have one shape.")
cppreflectui_compile_fail_message(mode_look_shape_layer_first constexpr "crui: the mode look 'tile' has another shape in the design 'dark_design' than in 'day_design': its layer number 1 is another part or state than in the first design. Both token files hold the group with the same entries, as the themes of crui::display::follow have one shape.")
cppreflectui_compile_fail_message(mode_look_shape_layer_second constexpr "crui: the mode look 'tile' has another shape in the design 'dark_design' than in 'day_design': its layer number 2 is another part or state than in the first design. Both token files hold the group with the same entries, as the themes of crui::display::follow have one shape.")
cppreflectui_compile_fail_message(mode_look_unknown_group constexpr "crui: the look 'page' has no group 'page' in the token file. The groups there: <<names>>. Did you mean 'panel'?")
cppreflectui_compile_fail_message(mode_look_no_designs static_assert "crui: no designs are named for crui::mode_look. Name the token file of each mode once, in a header that every file includes: template <> inline constexpr crui::mode_designs_of<day, dark> crui::mode_designs<crui::override>{}; with crui::design<day> and crui::design<dark> specialized as crui::design<crui::override> is for crui::look.")
cppreflectui_compile_fail(missing_header_image_file "crui::image_file is in <crui/image.hpp>: add #include <crui/image.hpp>")
cppreflectui_compile_fail(missing_header_swiped "crui::swiped is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>")
cppreflectui_compile_fail(missing_header_hold "crui::hold is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>")
cppreflectui_compile_fail(missing_header_dragged "crui::dragged is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>")
cppreflectui_compile_fail(missing_header_mask_file "crui::mask_file is in <crui/image.hpp>: add #include <crui/image.hpp>")
cppreflectui_compile_fail(missing_header_resolved_tokens "crui::resolved_tokens is in <crui/resolver.hpp>: add #include <crui/resolver.hpp>")
cppreflectui_compile_fail(missing_header_image_of "crui::image_of is in <crui/image.hpp>: add #include <crui/image.hpp>")
cppreflectui_compile_fail(missing_header_encoded_image "crui::encoded_image is in <crui/encoded_image.hpp>: add #include <crui/encoded_image.hpp>")
cppreflectui_compile_fail(missing_header_painted "crui::painted is in <crui/painted.hpp>: add #include <crui/painted.hpp>")
cppreflectui_compile_fail(painted_wrong_function "crui::painted takes a function of a line and the values of the states")
cppreflectui_compile_fail(painted_not_a_state "crui::painted follows states: each argument after the function is a crui::state or a crui::computed")
cppreflectui_compile_fail(painted_line_copied "a painted line is only good while the function it was given to runs")
cppreflectui_compile_fail(painted_line_assigned "a painted line is only good while the function it was given to runs")
cppreflectui_compile_fail(missing_header_collage "crui::collage is in <crui/collage.hpp>: add #include <crui/collage.hpp>")
cppreflectui_compile_fail(missing_header_collage_pictures "crui::collage_pictures is in <crui/collage.hpp>: add #include <crui/collage.hpp>")
cppreflectui_compile_fail(missing_header_collage_line "crui::collage_line is in <crui/collage.hpp>: add #include <crui/collage.hpp>")
cppreflectui_compile_fail(collage_no_slots "collage_slots")
cppreflectui_compile_fail(collage_line_one_point "line_points")
cppreflectui_compile_fail(collage_line_copied "a crui::collage keeps the address of its line")
cppreflectui_compile_fail(collage_temporary_line "crui::collage keeps the address of its line: declare it at namespace scope")
cppreflectui_compile_fail(collage_pictures_copied "a crui::collage keeps the address of its pictures")
cppreflectui_compile_fail(collage_temporary_picture "the collage keeps the address of the picture: it must outlive the call")
cppreflectui_compile_fail(collage_temporary_repeated "the collage keeps the address of the picture: it must outlive the call")
cppreflectui_compile_fail(collage_temporary_pictures "crui::collage keeps the address of its pictures: declare them at namespace scope")
cppreflectui_compile_fail(collage_picture_too_large "crui::collage shows a picture of at most 32767 pixels a side")
cppreflectui_compile_fail_message(collage_image_other_child static_assert "crui: the children of a crui::collage are pictures, each a crui::image({...}) with no children of its own. Put other widgets beside the collage: crui::group({...}, crui::collage(...), crui::label({...})).")
cppreflectui_compile_fail_message(collage_image_with_children static_assert "crui: the children of a crui::collage are pictures, each a crui::image({...}) with no children of its own. Put other widgets beside the collage: crui::group({...}, crui::collage(...), crui::label({...})).")
cppreflectui_compile_fail_message(collage_image_property static_assert "crui: a picture of a crui::collage takes only .src, .x, .y, .hidden and .inner_align, and this one sets .width. The collage draws it at its own size: size and turn all pictures with .scale and .turn of crui::collage, and put a widget beside the collage for anything else.")
cppreflectui_compile_fail_message(collage_image_no_source static_assert "crui: a picture of a crui::collage takes its pixels from a crui::pixels: write .src = crui::bind(picture). The collage copies the pixels itself, so no other source will do.")
cppreflectui_compile_fail_message(collage_image_source_constant static_assert "crui: a picture of a crui::collage takes its pixels from a crui::pixels: write .src = crui::bind(picture). The collage copies the pixels itself, so no other source will do.")
cppreflectui_compile_fail_message(collage_image_source_state static_assert "crui: a picture of a crui::collage takes its pixels from a crui::pixels: write .src = crui::bind(picture). The collage copies the pixels itself, so no other source will do.")
cppreflectui_compile_fail(collage_image_too_large "crui::collage shows a picture of at most 32767 pixels a side")
cppreflectui_compile_fail_message(collage_image_percent static_assert "crui: the .x and .y of a picture of a crui::collage are pixels from the collage's point (0, 0), not a percentage or crui::size_content: write .x = 12 * crui::px.")
cppreflectui_compile_fail_message(collage_image_inner_align static_assert "crui: the .inner_align of a picture of a crui::collage is \"tile\", for a picture that goes on in every direction, or is left out: .x and .y place a picture.")
cppreflectui_compile_fail_message(collage_image_field_place static_assert "crui: the .x and .y of a picture of a crui::collage are a length or follow a state of one: .x = 12 * crui::px, or .x = crui::bind(marker_x).")
cppreflectui_compile_fail_message(collage_image_field_hidden static_assert "crui: the .hidden of a picture of a crui::collage is true, false or follows a state: .hidden = crui::bind(lost).")
cppreflectui_compile_fail_message(collage_scale_wrong_type static_assert "crui: the .scale of a crui::collage follows a size, a crui::scale. Bind a state of one: `constinit crui::state zoom{crui::scale{256}};`, then .scale = crui::bind(zoom).")
cppreflectui_compile_fail_message(collage_turn_angle static_assert "crui: the .turn of a crui::collage follows tenths of a degree, a crui::decidegrees. Bind a state of one: `constinit crui::state heading{crui::decidegrees{0}};`, then .turn = crui::bind(heading).")
cppreflectui_compile_fail_message(collage_place_wrong_type static_assert "crui: the .x and .y of a crui::collage follow how far it is moved, a length. Bind a state of one: `constinit crui::state pan{0 * crui::px};`, then .x = crui::bind(pan).")
cppreflectui_compile_fail(missing_header_pixels "crui::pixels is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>")
cppreflectui_compile_fail(missing_header_pixel_room "crui::pixel_room is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>")
cppreflectui_compile_fail(pixels_temporary_room "the picture keeps the address of its room: declare the room first")
cppreflectui_compile_fail(pixels_copied "the widgets that follow a crui::pixels keep its address")
cppreflectui_compile_fail(pixels_assigned "the widgets that follow a crui::pixels keep its address")
cppreflectui_compile_fail(pixel_room_no_size "pixel_size")
cppreflectui_compile_fail(pixels_no_size "pixel_size")
cppreflectui_compile_fail(missing_header_runtime "crui::runtime is in <crui/runtime.hpp>: add #include <crui/runtime.hpp>")
cppreflectui_compile_fail(missing_header_one_of "crui::one_of is in <crui/one_of.hpp>: add #include <crui/one_of.hpp>")
cppreflectui_compile_fail(missing_header_pointer "crui::pointer is in <crui/pointer.hpp>: add #include <crui/pointer.hpp>")
cppreflectui_compile_fail(missing_header_touch "crui::touch is in <crui/touch.hpp>: add #include <crui/touch.hpp>")
cppreflectui_compile_fail(touch_temporary_display "the touch keeps a pointer to its display: declare the display first, then the touch")
cppreflectui_compile_fail(touch_queue_too_large "Capacity <= .*most_pointer_samples")
cppreflectui_compile_fail(missing_header_encoder "crui::encoder is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>")
cppreflectui_compile_fail(missing_header_turned "crui::turned is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>")
cppreflectui_compile_fail(encoder_temporary_display "the encoder keeps a pointer to its display: declare the display first, then the encoder")

# crui::shown and crui::when (crui/shown.hpp).
cppreflectui_compile_fail(shown_not_enum "crui::shown follows a crui::state or a crui::computed of an enum or a bool")
cppreflectui_compile_fail(shown_missing_value "crui::shown does not cover: ink. Add an arm for each. crui::is<value>\\(\\) shows nothing for it.")
cppreflectui_compile_fail(shown_duplicate_value "crui::shown has two arms for home. Each value needs one. one arm may name several")
cppreflectui_compile_fail(shown_duplicate_later_value "crui::shown has two arms for ink. Each value needs one. one arm may name several")
cppreflectui_compile_fail(shown_tree_twice "crui::shown shows the tree .*a in two arms. Name both values in one arm: crui::is<a, b>")
cppreflectui_compile_fail(shown_other_enum "crui::shown follows a state of page, and an arm names a value of look")
cppreflectui_compile_fail_message(shown_not_an_arm static_assert "crui::shown takes arms: crui::is<value>(tree), crui::is<value>() for nothing, and a last crui::otherwise(tree). A tree is a constexpr variable: constexpr auto home = crui::column(...);")
cppreflectui_compile_fail_message(shown_not_an_arm_among_arms static_assert "crui::shown takes arms: crui::is<value>(tree), crui::is<value>() for nothing, and a last crui::otherwise(tree). A tree is a constexpr variable: constexpr auto home = crui::column(...);")
cppreflectui_compile_fail(shown_otherwise_not_last "crui::shown: crui::otherwise must be the last arm")
cppreflectui_compile_fail(shown_two_otherwise "crui::shown has more than one crui::otherwise arm")
cppreflectui_compile_fail(shown_needless_otherwise "crui::shown already covers every value, so its crui::otherwise arm can never be shown")
cppreflectui_compile_fail(shown_sibling "crui::shown is the only child of its widget. Give it a widget of its own")
cppreflectui_compile_fail(shown_on_shown_other_tree "the function of .on_shown takes the crui::held of another tree than its arm shows. Write void f\\(crui::held<.*a>\\)")
cppreflectui_compile_fail(shown_inline_tree "the tree of an arm of crui::shown is a constexpr variable of its own")
cppreflectui_compile_fail(shown_in_each_row "a row of crui::each cannot hold a node that keeps run-time storage yet")
cppreflectui_compile_fail(shown_alive_zero "crui::shown needs a slot for the page it shows: .alive = 1 or more.")
cppreflectui_compile_fail(shown_alive_one_with_transition "a page that enters or leaves is alive beside the other one, so .enter and .leave need .alive = 2")
cppreflectui_compile_fail(shown_alive_one_with_back_transition "a page that enters or leaves is alive beside the other one, so .enter and .leave need .alive = 2")
cppreflectui_compile_fail(shown_alive_one_with_arm_transition "a page that enters or leaves is alive beside the other one, so .enter and .leave need .alive = 2")
cppreflectui_compile_fail(shown_page_on_shown_in_arm "a page of another file takes its .on_shown in its own file: constinit const crui::page home_page = crui::page_of<ui, \\{.on_shown = &f\\}>")
cppreflectui_compile_fail(shown_transition_two_properties "contract predicate is false in constant expression")
cppreflectui_compile_fail(page_of_wrong_hook "crui::page_of<ui, \\{.on_shown = ..., .on_front = ...\\}>: the function of .on_shown takes the crui::held of another tree than the page.s. Write void f\\(crui::held<.*a>\\)")
cppreflectui_compile_fail(shown_on_front_wrong_shape "crui::shown: .on_shown and .on_front take a function void f\\(crui::held<tree>\\), where tree is the tree of the arm")
cppreflectui_compile_fail(shown_on_front_other_tree "the function of .on_front takes the crui::held of another tree than its arm shows. Write void f\\(crui::held<.*a>\\)")
# The cases of a program's features and the journeys that verify them (crui/features.hpp).
cppreflectui_compile_fail_message(features_no_journey constexpr "crui: no journey verifies these cases: basket.empty, basket.full. Name each among the cases of a crui::journey, or say why it has none: .proof = crui::unverified<\"why\">.")
cppreflectui_compile_fail_message(features_stale_reason constexpr "crui: these cases say crui::unverified and a journey verifies them: basket.empty. Take the .proof away: the reason no longer holds.")
cppreflectui_compile_fail_message(features_no_about constexpr "crui: the feature basket does not say what it is. Give it a member: static constexpr crui::feature about{.title = \"...\", .tells = \"...\"};")
cppreflectui_compile_fail_message(journey_no_function static_assert "crui::journey: the first argument is the scenario's function, such as &a_pull, and the cases it verifies follow: crui::journey<&a_pull, features::launcher::pull>.")
cppreflectui_compile_fail_message(journey_no_case static_assert "crui::journey names the cases it verifies: crui::journey<&a_pull, features::launcher::pull>. A scenario that verifies nothing a feature promises is no journey.")
cppreflectui_compile_fail_message(journey_not_a_case static_assert "crui::journey verifies cases: each argument after the function is a crui::use_case or a crui::edge_case of a feature, such as features::launcher::pull.")
cppreflectui_compile_fail_message(journey_case_twice static_assert "crui::journey names a case twice. Name each case it verifies once.")
cppreflectui_compile_fail_message(journey_no_title deleted "crui: a feature, a case and a journey say what they are: .title = \"...\" for a feature and a journey, .tells = \"...\" for a feature, .says = \"...\" for a case.")
cppreflectui_compile_fail_message(journey_foreign_case constexpr "crui: the journey sale verifies a case that is no member of a feature of the struct given. Declare the case in a feature there.")
cppreflectui_compile_fail_message(journeys_two_run_types constexpr "crui: the journey count has a function of another type than the first journey. A program's journeys are run from one list, so their functions take the same parameters and return the same type.")
cppreflectui_compile_fail_message(journeys_none constexpr "crui: the struct journeys holds no journey. Give it members: static constexpr crui::journey<&a_pull, features::launcher::pull> launcher_pull{.title = \"...\"};")
# .on_left, and crui::navigator (crui/navigator.hpp).
cppreflectui_compile_fail_message(shown_on_left_state static_assert "crui::shown: .on_left runs when a screen leaves the history of a crui::navigator, and a state has no history. Show a crui::navigator (crui/navigator.hpp), or follow the state with a crui::effect.")
cppreflectui_compile_fail_message(shown_no_back_swipe_state static_assert "crui::shown: .no_back_swipe is about the gesture that goes back in a crui::navigator, and a state has none. Show a crui::navigator (crui/navigator.hpp), or leave the option out.")
cppreflectui_compile_fail_message(navigator_no_back static_assert "crui::shown(nav, ...) needs the gesture that goes back, one for every screen: crui::shown(nav, {.back = crui::swipe_from(\"bottom\", tok.layout.edge)}, ...).")
cppreflectui_compile_fail_message(navigator_no_options deleted "crui::shown(nav, ...) needs the gesture that goes back, one for every screen: crui::shown(nav, {.back = crui::swipe_from(\"bottom\", tok.layout.edge)}, ...).")
cppreflectui_compile_fail_message(navigator_missing_screen static_assert "crui::shown does not cover: home. Add an arm for each; crui::is<value>() shows nothing for it.")
cppreflectui_compile_fail_message(navigator_not_an_enum static_assert "crui::navigator takes an enum that names the screens: enum class screen { map, home }; constinit crui::navigator nav{screen::home};")
cppreflectui_compile_fail(navigator_home_no_screen "contract predicate is false in constant expression")
cppreflectui_compile_fail(navigator_home_no_screen_folded "contract predicate is false in constant expression")
cppreflectui_compile_fail_message(navigator_assigned deleted "a crui::navigator is not set, so that every screen has a way back: nav.go(s) shows s over the screen that stands, nav.replace(s) in its place")
cppreflectui_compile_fail_message(navigator_set deleted "a crui::navigator is not set, so that every screen has a way back: nav.go(s) shows s over the screen that stands, nav.replace(s) in its place")
cppreflectui_compile_fail_message(navigator_bound deleted "crui: a property does not take the screen itself. Say what it shows for each screen with a crui::computed, and bind that: constinit crui::computed on_the_map{[](screen s) { return s == screen::map; }, nav};, then crui::bind(on_the_map).")
cppreflectui_compile_fail_message(navigator_unknown_edge constexpr "crui::swipe_from has no edge 'botom'. Its edges: left, top, right, bottom.")
cppreflectui_compile_fail_message(navigator_no_depth constexpr "crui::swipe_from: the depth of the edge is more than nothing: crui::swipe_from(\"bottom\", 24 * crui::px).")
cppreflectui_compile_fail_message(navigator_page_on_left_in_arm static_assert "crui::shown: a page of another file takes its .on_left in its own file: constinit const crui::page home_page = crui::page_of<ui, {.on_left = &f}>;")
# Settings that outlive the program (crui/keep.hpp).
cppreflectui_compile_fail_message(keep_no_range static_assert "crui::keeper: `volume` is a number with no range, so a wrong number in the store could not be told from a right one. Say what it may be: crui::state_between<crui::counter, 0, 100>.")
cppreflectui_compile_fail_message(keep_no_state static_assert "crui::keeper: `volume` is no crui::state. A struct of settings holds states only: crui::state<crui::counter> volume{crui::counter{40}};")
cppreflectui_compile_fail_message(keep_text static_assert "crui::keeper: `name` holds a text, a colour or a length, and a store keeps numbers. Keep what it is made from: a number, a bool or an enum.")
cppreflectui_compile_fail_message(keep_long_name static_assert "crui::keeper: `notifications_on` has a name of more than 15 characters, and its name is the key of the store. Give it a shorter one.")
cppreflectui_compile_fail_message(keep_nothing static_assert "crui::keeper keeps a struct whose members are states: struct settings { crui::state<bool> muted{false}; }; constinit settings set; crui::keeper keeps{store, set};")
cppreflectui_compile_fail_message(state_between_bool static_assert "crui::state_between says what a number may be. A bool and an enum know their values: leave the range out, crui::state<bool> muted{false};")
cppreflectui_compile_fail_message(state_between_reversed static_assert "crui::state_between<T, Least, Most>: Least is more than Most, so no number is in between.")
cppreflectui_compile_fail(state_between_start "contract predicate is false in constant expression")
cppreflectui_compile_fail_message(missing_header_keeper static_assert "crui::keeper is in <crui/keep.hpp>: add #include <crui/keep.hpp>")
# A screen that rests (crui/screen_rest.hpp).
cppreflectui_compile_fail(screen_rest_temporary_state "the screen follows the state: give it one that lives as long")
cppreflectui_compile_fail(screen_rest_temporary_switch "the screen follows the state: give it one that lives as long")
cppreflectui_compile_fail_message(missing_header_screen_rest static_assert "crui::screen_rest is in <crui/screen_rest.hpp>: add #include <crui/screen_rest.hpp>")
cppreflectui_compile_fail_message(missing_header_navigator static_assert "crui::navigator is in <crui/navigator.hpp>: add #include <crui/navigator.hpp>")
cppreflectui_compile_fail_message(missing_header_swipe_from deleted "crui::swipe_from is in <crui/navigator.hpp>: add #include <crui/navigator.hpp>")
cppreflectui_compile_fail(page_of_wrong_front "the function of .on_front takes the crui::held of another tree than the page.s")
cppreflectui_compile_fail(when_not_bool "crui::when follows a crui::state or a crui::computed of a bool")
# The children as arguments: a wrong one is named, with the form that works.
cppreflectui_compile_fail_message(children_not_a_child static_assert "crui: after the properties come the children, each a widget or a crui::each, crui::shown, crui::when or crui::for_each: crui::group({...}, crui::label({...}), crui::button({...})).")
cppreflectui_compile_fail_message(children_alone_not_a_child static_assert "crui: after the properties come the children, each a widget or a crui::each, crui::shown, crui::when or crui::for_each: crui::group({...}, crui::label({...}), crui::button({...})).")
cppreflectui_compile_fail_message(each_row_not_a_tree static_assert "crui: the last argument of crui::each is its row template, one widget: crui::each(tracks, &track::id, {...}, track_row).")
cppreflectui_compile_fail_message(each_row_then_more static_assert "crui: the last argument of crui::each is its row template, one widget: crui::each(tracks, &track::id, {...}, track_row).")
cppreflectui_compile_fail_message(each_visible_row_storage static_assert "crui: a row of crui::each_visible cannot hold a node that keeps run-time storage yet: its rows are built outside the tree's storage. Put that node outside the row template.")
cppreflectui_compile_fail_message(each_visible_row_aligned static_assert "crui: the window of crui::each_visible places its rows, from its top downward: the row template's own widget sets no .y and no .align. Put that widget in a crui::group and give the group to crui::each_visible.")
cppreflectui_compile_fail_message(each_visible_row_placed static_assert "crui: the window of crui::each_visible places its rows, from its top downward: the row template's own widget sets no .y and no .align. Put that widget in a crui::group and give the group to crui::each_visible.")
cppreflectui_compile_fail_message(each_visible_row_no_default static_assert "crui: a kept widget of crui::each_visible that shows no row shows an empty one, so the row type is made without arguments. Give its members default values.")
cppreflectui_compile_fail_message(each_visible_no_place static_assert "crui: crui::each_visible needs the state its list's place follows: crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, row).")
cppreflectui_compile_fail_message(each_visible_row_size static_assert "crui: .row_size of crui::each_visible is the way from one row to the next, in pixels and more than none: .row_size = 128 * crui::px.")
cppreflectui_compile_fail_message(each_visible_no_rows static_assert "crui: .rows of crui::each_visible is how many rows are kept: as many as the window shows at once, the ones its edges cut too. Give it: .rows = 5.")
cppreflectui_compile_fail_message(each_visible_place_wrong_type static_assert "crui: .at follows how far the list has moved, a length. Bind a state of one: `constinit crui::state pan{0 * crui::px};`, then .at = crui::bind(pan).")
cppreflectui_compile_fail_message(each_visible_row_not_a_tree deleted "crui: crui::each_visible takes a crui::list, its options in braces and one row template, a widget: crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, entry_row).")
cppreflectui_compile_fail_message(each_visible_no_options deleted "crui: crui::each_visible needs its options before the row template: where the list stands, how far one row is from the next, and how many rows are kept: crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, entry_row).")
cppreflectui_compile_fail_message(each_plain_row_not_a_tree static_assert "crui: crui::each takes the options in braces, then the row template: crui::each(tracks, &track::id, {...}, track_row).")
cppreflectui_compile_fail_message(when_second_not_a_tree deleted "crui::when follows a crui::state or a crui::computed of a bool, and shows one tree: crui::when(online, online_ui).")
cppreflectui_compile_fail(shown_arms_not_enum "crui::shown follows a crui::state or a crui::computed of an enum or a bool")
cppreflectui_compile_fail(shown_under_place "crui::place leaves the widgets to their parent, and this tree keeps run-time storage")
cppreflectui_compile_fail(missing_header_shown "crui::shown is in <crui/shown.hpp>: add #include <crui/shown.hpp>")
cppreflectui_compile_fail(missing_header_when "crui::when is in <crui/shown.hpp>: add #include <crui/shown.hpp>")
cppreflectui_compile_fail(missing_header_shown_arm "crui::is<...>\\(tree\\) is an arm of crui::shown, in <crui/shown.hpp>: add #include <crui/shown.hpp>")

# Icons (crui/icons.hpp): a name that is no icon lists the nearest.
cppreflectui_compile_fail_message(icon_unknown_name constexpr "crui: there is no icon 'arow-left' in Phosphor. Did you mean 'arrow-left'? The nearest names: arrow-left, caret-left, align-left, copyleft, arrow-down.")
cppreflectui_compile_fail_message(icon_far_name constexpr "crui: there is no icon 'steam-engine' in Phosphor. The nearest names: steam-logo, gear-fine, bell-ringing, champagne, dots-nine.")
cppreflectui_compile_fail_message(icon_name_too_long constexpr "crui: there is no icon 'the-gear-icon-at-the-top-right-corner' in Phosphor.")

# Gestures (crui/gesture.hpp).
cppreflectui_compile_fail_message(hold_progress_not_percent deleted "crui: the progress of crui::hold is a crui::state<crui::percent>: crui::state<crui::percent> progress{crui::percent{0}}. It goes from 0 to 100 while the finger stays.")
cppreflectui_compile_fail_message(dragged_names_nothing deleted "crui: crui::dragged names the states that follow the finger: crui::dragged(widget, {.x = crui::against_finger(pan, first, last)}), with .y for the other direction.")
cppreflectui_compile_fail_message(dragged_state_not_a_number deleted "crui: a finger moves a state of one whole number: a length, a crui::percent, a crui::counter, a named number, an integer or a quantity with an integer number.")
cppreflectui_compile_fail_message(dragged_state_against_not_a_number deleted "crui: a finger moves a state of one whole number: a length, a crui::percent, a crui::counter, a named number, an integer or a quantity with an integer number.")
cppreflectui_compile_fail_message(dragged_pinch_not_a_scale deleted "crui: two fingers size a state of crui::scale: crui::state<crui::scale> zoom{crui::scale{256}}, and crui::with_pinch(zoom, crui::scale{128}, crui::scale{1024}). 256 is the thing's own size.")
cppreflectui_compile_fail_message(dragged_twist_not_an_angle deleted "crui: two fingers turn a state of crui::angle or of crui::decidegrees: crui::state<crui::angle> heading{0 * crui::deg}, and crui::with_twist(heading).")
cppreflectui_compile_fail_message(dragged_pinch_as_a_direction deleted "crui: a scale follows two fingers: it is the .scale of crui::dragged, not its .x or .y.")
cppreflectui_compile_fail_message(dragged_twist_as_a_direction deleted "crui: a heading follows two fingers: it is the .turn of crui::dragged, not its .x or .y.")
cppreflectui_compile_fail(swiped_not_a_view "no matching function for call to 'swiped\\(int\\)'")
