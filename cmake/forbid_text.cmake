# Checks after a program is linked that it holds none of the texts of a list
# (tools/check_no_text.py), and fails the build when it does:
#
#   cppreflectui_forbid_text(<target> <list> [WHOLE] [KNOWN <known>])
#
# <list> is a file, also one that a command of the calling directory writes. WHOLE counts a text only
# as a whole C string, and KNOWN names the hits that are not fixed yet, which are reported and do not
# fail. The check is a target of its own, built with all, so it needs no hand on the target: <target>
# may be an executable or a library of any directory, such as the <name>.elf of an ESP-IDF project.
# It runs again until it passes.

# In the cache, so that a program that added CppReflectUI as a sub-directory sees it.
cmake_path(ABSOLUTE_PATH CMAKE_CURRENT_LIST_DIR NORMALIZE OUTPUT_VARIABLE cppreflectui_forbid_cmake_dir)
set(CPPREFLECTUI_CHECK_NO_TEXT_SCRIPT ${cppreflectui_forbid_cmake_dir}/../tools/check_no_text.py CACHE INTERNAL "")

function(cppreflectui_forbid_text target list)
  cmake_parse_arguments(PARSE_ARGV 2 arg "WHOLE" "KNOWN" "")
  if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR "cppreflectui_forbid_text(<target> <list> [WHOLE] [KNOWN <known>])")
  endif()
  if(NOT TARGET ${target})
    message(FATAL_ERROR "cppreflectui_forbid_text: there is no target ${target}")
  endif()
  # A rule that a program asked for is never skipped in silence.
  if(NOT Python3_Interpreter_FOUND)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
  endif()
  cmake_path(ABSOLUTE_PATH list BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  set(options)
  set(inputs ${list})
  if(arg_WHOLE)
    list(APPEND options --whole)
  endif()
  if(arg_KNOWN)
    cmake_path(ABSOLUTE_PATH arg_KNOWN BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    list(APPEND options --known ${arg_KNOWN})
    list(APPEND inputs ${arg_KNOWN})
  endif()
  set(stamp ${CMAKE_CURRENT_BINARY_DIR}/cppreflectui_forbid_text/${target}.stamp)
  add_custom_command(
    OUTPUT ${stamp}
    COMMAND Python3::Interpreter ${CPPREFLECTUI_CHECK_NO_TEXT_SCRIPT} $<TARGET_FILE:${target}>
            --forbidden ${list} ${options} --stamp ${stamp}
    DEPENDS ${target} $<TARGET_FILE:${target}> ${inputs} ${CPPREFLECTUI_CHECK_NO_TEXT_SCRIPT}
    COMMENT "CppReflectUI: checking that ${target} holds no forbidden text"
    VERBATIM)
  add_custom_target(${target}_cppreflectui_no_text ALL DEPENDS ${stamp})
endfunction()
