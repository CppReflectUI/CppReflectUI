# Keeps a program's manual true to the scenarios it shows (tools/manual.py):
#
#   cppreflectui_manual(<name> PAGE <file> FEATURES <file> RUN <file> SCREENSHOTS <directory> REPORT <test>)
#
# <name> is a test that fails when the page PAGE is not what `manual.py sync` writes from the features of
# FEATURES and the run document RUN, when a picture beside the page is not the run's in SCREENSHOTS, when a
# scenario the page tells did not pass, or when a feature has no chapter and does not say why. REPORT is the
# test of cppreflectui_scenario_report that writes RUN: the manual is checked after it.

# In the cache, so that a program that added CppReflectUI as a sub-directory sees it.
cmake_path(ABSOLUTE_PATH CMAKE_CURRENT_LIST_DIR NORMALIZE OUTPUT_VARIABLE cppreflectui_manual_cmake_dir)
set(CPPREFLECTUI_MANUAL_SCRIPT ${cppreflectui_manual_cmake_dir}/../tools/manual.py CACHE INTERNAL "")

function(cppreflectui_manual name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "PAGE;FEATURES;RUN;SCREENSHOTS;REPORT" "")
  if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES OR NOT arg_PAGE OR NOT arg_FEATURES OR NOT arg_RUN
     OR NOT arg_SCREENSHOTS OR NOT arg_REPORT)
    message(FATAL_ERROR "cppreflectui_manual(<name> PAGE <file> FEATURES <file> RUN <file> "
                        "SCREENSHOTS <directory> REPORT <test>)")
  endif()
  if(NOT Python3_Interpreter_FOUND)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
  endif()
  cmake_path(ABSOLUTE_PATH arg_PAGE BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE)
  cmake_path(ABSOLUTE_PATH arg_FEATURES BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE)
  add_test(NAME ${name}
           COMMAND Python3::Interpreter ${CPPREFLECTUI_MANUAL_SCRIPT} check ${arg_PAGE} --features ${arg_FEATURES}
                   --run ${arg_RUN} --screenshots ${arg_SCREENSHOTS})
  set_property(TEST ${arg_REPORT} APPEND PROPERTY FIXTURES_SETUP ${name}_run)
  set_tests_properties(${name} PROPERTIES FIXTURES_REQUIRED ${name}_run)
endfunction()
