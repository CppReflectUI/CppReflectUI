# Everything a program's scenarios give, from one call: a test of each scenario in a process of its own,
# the check that the committed list of features is what the program declares, the report of the run with
# the pictures of its steps, and the check of the user manual against that run.
#
#   cppreflectui_scenario_tests(<prefix> PROGRAM <target> DATA <features.json>
#                               [EXCEPT <regex>] [RUNS <directory>] [OUT <directory>]
#                               [MANUAL <page>] [SCREENCAST] [TESTS <variable>])
#
# PROGRAM is a program of crui::scenario_host (crui/scenario_host.hpp): it prints its list for --features
# and runs a scenario by its name. DATA is that list as a committed file; the tests are made from it, so
# a scenario has no test before the file is written (the build then says how).
#
#   <prefix>_features     the file is what the program prints
#   <prefix>_<scenario>   one for each scenario of the file whose name does not match EXCEPT
#   <prefix>_report       after them, passed or not: OUT/report.html, run.json and run.xml
#   <prefix>_manual       with MANUAL: the page tells only scenarios that passed and shows their pictures
#
# RUNS (default <prefix>_runs in the build directory) takes what each scenario said, <scenario>.log, and
# its pictures, screenshots/. OUT defaults to <prefix>_report. SCREENCAST keeps the frames too, and the
# report shows each scenario as it moved; it takes minutes. TESTS names a variable that gets the tests of
# the scenarios, for a property of the caller's own.

function(cppreflectui_scenario_tests prefix)
  cmake_parse_arguments(PARSE_ARGV 1 arg "SCREENCAST" "PROGRAM;DATA;EXCEPT;RUNS;OUT;MANUAL;TESTS" "")
  if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES OR NOT arg_PROGRAM OR NOT arg_DATA)
    message(FATAL_ERROR "cppreflectui_scenario_tests(<prefix> PROGRAM <target> DATA <features.json> "
                        "[EXCEPT <regex>] [RUNS <directory>] [OUT <directory>] [MANUAL <page>] [SCREENCAST] "
                        "[TESTS <variable>])")
  endif()
  if(NOT Python3_Interpreter_FOUND)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
  endif()
  if(NOT arg_RUNS)
    set(arg_RUNS ${CMAKE_CURRENT_BINARY_DIR}/${prefix}_runs)
  endif()
  if(NOT arg_OUT)
    set(arg_OUT ${CMAKE_CURRENT_BINARY_DIR}/${prefix}_report)
  endif()
  cppreflectui_features_data(${prefix}_features PROGRAM ${arg_PROGRAM} ARGUMENT --features DATA ${arg_DATA})
  set(left_out)
  if(arg_EXCEPT)
    set(left_out EXCEPT ${arg_EXCEPT})
  endif()
  cppreflectui_feature_scenarios(scenarios DATA ${arg_DATA} ${left_out})
  set(pictures ${arg_RUNS}/screenshots)
  file(MAKE_DIRECTORY ${pictures})
  set(kept_frames)
  set(shown_frames)
  if(arg_SCREENCAST)
    file(MAKE_DIRECTORY ${arg_RUNS}/screencast)
    set(kept_frames --screencast ${arg_RUNS}/screencast)
    set(shown_frames SCREENCAST ${arg_RUNS}/screencast)
  endif()
  set(tests)
  foreach(scenario IN LISTS scenarios)
    add_test(NAME ${prefix}_${scenario}
             COMMAND Python3::Interpreter ${CPPREFLECTUI_SCENARIO_REPORT_SCRIPT} --check
                     --log ${arg_RUNS}/${scenario}.log --run $<TARGET_FILE:${arg_PROGRAM}>
                     --screenshots ${pictures} ${kept_frames} ${scenario})
    list(APPEND tests ${prefix}_${scenario})
  endforeach()
  if(arg_TESTS)
    set(${arg_TESTS} ${tests} PARENT_SCOPE)
  endif()
  if(NOT tests)
    return()  # the list is not written yet: cppreflectui_feature_scenarios has said how to write it
  endif()
  cppreflectui_scenario_report(${prefix}_report RUNS ${arg_RUNS} OUT ${arg_OUT} SCREENSHOTS ${pictures}
                               ${shown_frames} AFTER ${tests})
  if(arg_MANUAL)
    cppreflectui_manual(${prefix}_manual PAGE ${arg_MANUAL} FEATURES ${arg_DATA} RUN ${arg_OUT}/run.json
                        SCREENSHOTS ${pictures} REPORT ${prefix}_report)
  endif()
endfunction()
