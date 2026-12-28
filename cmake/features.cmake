# A program's features and journeys as a committed file (crui/features_json.hpp, docs/features.md):
#
#   cppreflectui_features_data(<name> PROGRAM <target> [ARGUMENT <argument>] DATA <file>)
#
# <name> is a test that runs PROGRAM, with ARGUMENT when the program prints the document only when asked, and
# fails when it prints anything but the file DATA. The program prints crui::features_json<features,
# journeys>(). The failure says the command that writes the file again.
#
#   cppreflectui_feature_scenarios(<variable> DATA <file> [EXCEPT <regex>])
#
# sets <variable> to the names of the scenarios in DATA, in the file's order, without those that match
# EXCEPT. A project makes its tests from it, so a new journey needs no line in a list. The file is a
# dependency of the configure step: a changed file configures again. Without the file the list is empty and
# a warning says how to write it; the test of cppreflectui_features_data fails until it is there.

# In the cache, so that a program that added CppReflectUI as a sub-directory sees it.
cmake_path(ABSOLUTE_PATH CMAKE_CURRENT_LIST_DIR NORMALIZE OUTPUT_VARIABLE cppreflectui_features_cmake_dir)
set(CPPREFLECTUI_EXPECT_OUTPUT_SCRIPT ${cppreflectui_features_cmake_dir}/../tests/expect_output.cmake CACHE INTERNAL "")

function(cppreflectui_features_data name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "PROGRAM;ARGUMENT;DATA" "")
  if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES OR NOT arg_PROGRAM OR NOT arg_DATA)
    message(FATAL_ERROR "cppreflectui_features_data(<name> PROGRAM <target> [ARGUMENT <argument>] DATA <file>)")
  endif()
  set(asked)
  if(arg_ARGUMENT)
    set(asked -DARGUMENT=${arg_ARGUMENT})
  endif()
  cmake_path(ABSOLUTE_PATH arg_DATA BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE)
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:${arg_PROGRAM}> ${asked} -DEXPECTED=${arg_DATA}
                                -P ${CPPREFLECTUI_EXPECT_OUTPUT_SCRIPT})
endfunction()

function(cppreflectui_feature_scenarios variable)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "DATA;EXCEPT" "")
  if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES OR NOT arg_DATA)
    message(FATAL_ERROR "cppreflectui_feature_scenarios(<variable> DATA <file> [EXCEPT <regex>])")
  endif()
  cmake_path(ABSOLUTE_PATH arg_DATA BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE)
  if(NOT EXISTS ${arg_DATA})
    # No error: the program that prints the file is built by this very configuration.
    message(WARNING "cppreflectui_feature_scenarios: ${arg_DATA} does not exist, so it names no scenario. Build "
                    "the program that prints crui::features_json, write its output there and configure again.")
    set(${variable} "" PARENT_SCOPE)
    return()
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${arg_DATA})
  file(READ ${arg_DATA} document)
  string(JSON count LENGTH "${document}" scenarios)
  set(names)
  if(count GREATER 0)
    math(EXPR last "${count} - 1")
    foreach(at RANGE ${last})
      string(JSON one GET "${document}" scenarios ${at} name)
      if(NOT arg_EXCEPT OR NOT one MATCHES "${arg_EXCEPT}")
        list(APPEND names ${one})
      endif()
    endforeach()
  endif()
  set(${variable} ${names} PARENT_SCOPE)
endfunction()
