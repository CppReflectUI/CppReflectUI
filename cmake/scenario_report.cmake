# Writes one report of the scenarios a program's tests ran (tools/scenario_report.py), with the pictures
# they took:
#
#   cppreflectui_scenario_report(<name> RUNS <directory> OUT <directory> [SCREENSHOTS <directory>]
#                                [SCREENCAST <directory> [LOOK_MS <milliseconds>]] [PLACE <place>] AFTER <test>...)
#
# <name> is a test that reads every .log of RUNS, the lines the tests kept with `--log`, and writes
# report.html, run.json and run.xml into OUT. It runs after the tests of AFTER, whether they passed or
# not, and also when only some of them were asked for: the report is of the newest run of each scenario.
# It judges no scenario, the tests do. SCREENSHOTS is where the scenarios wrote their pictures; the page holds
# them, and the test fails when a picture a scenario said it took is not there. SCREENCAST is where the scenarios kept their frames, as <name>-frame-<number>.png: each scenario becomes a
# moving picture in OUT/screencasts, which the page shows; LOOK_MS is the time between two looks of the run, whose numbers the frames carry. PLACE is where the run happened, `desk` unless given. The commit is the one of the source tree,
# with a `+` when files had changed.

# In the cache, so that a program that added CppReflectUI as a sub-directory sees it.
cmake_path(ABSOLUTE_PATH CMAKE_CURRENT_LIST_DIR NORMALIZE OUTPUT_VARIABLE cppreflectui_report_cmake_dir)
set(CPPREFLECTUI_SCENARIO_REPORT_SCRIPT ${cppreflectui_report_cmake_dir}/../tools/scenario_report.py CACHE INTERNAL "")

function(cppreflectui_scenario_report name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "RUNS;OUT;SCREENSHOTS;SCREENCAST;LOOK_MS;PLACE" "AFTER")
  if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES OR NOT arg_RUNS OR NOT arg_OUT OR NOT arg_AFTER)
    message(FATAL_ERROR "cppreflectui_scenario_report(<name> RUNS <directory> OUT <directory> "
                        "[SCREENSHOTS <directory>] [SCREENCAST <directory> [LOOK_MS <milliseconds>]] [PLACE <place>] "
                        "AFTER <test>...)")
  endif()
  if(NOT Python3_Interpreter_FOUND)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
  endif()
  set(options)
  if(arg_SCREENSHOTS)
    file(MAKE_DIRECTORY ${arg_SCREENSHOTS})
    list(APPEND options --screenshots ${arg_SCREENSHOTS})
  endif()
  if(arg_SCREENCAST)
    file(MAKE_DIRECTORY ${arg_SCREENCAST})
    list(APPEND options --screencast ${arg_SCREENCAST} --screencasts ${arg_OUT}/screencasts)
    if(arg_LOOK_MS)
      list(APPEND options --look-ms ${arg_LOOK_MS})
    endif()
  endif()
  if(arg_PLACE)
    list(APPEND options --place ${arg_PLACE})
  endif()
  file(MAKE_DIRECTORY ${arg_OUT})
  add_test(NAME ${name}
           COMMAND Python3::Interpreter ${CPPREFLECTUI_SCENARIO_REPORT_SCRIPT} --commit-of ${CMAKE_SOURCE_DIR}
                   ${options} --html ${arg_OUT}/report.html --json ${arg_OUT}/run.json --junit ${arg_OUT}/run.xml
                   ${arg_RUNS})
  set_tests_properties(${name} PROPERTIES FIXTURES_CLEANUP ${name}_runs)
  set_property(TEST ${arg_AFTER} APPEND PROPERTY FIXTURES_REQUIRED ${name}_runs)
endfunction()
