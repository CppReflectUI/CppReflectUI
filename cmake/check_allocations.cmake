# Fails the build when an object file of a target calls an allocation function at a place that nobody
# listed (tools/check_allocations.py, docs/allocation-sites.md):
#
#   cppreflectui_allocation_sites(<target> KNOWN <known>)
#
# <known> lists each site, "<object> <function>: <reason>", with "*" for every object; a listed site
# that no longer occurs fails too. <target> is an executable or a static or object library. The check
# runs again when an object, the known file or the tool changes.

# In the cache, so that a program that added CppReflectUI as a sub-directory sees it.
cmake_path(ABSOLUTE_PATH CMAKE_CURRENT_LIST_DIR NORMALIZE OUTPUT_VARIABLE cppreflectui_allocations_cmake_dir)
set(CPPREFLECTUI_CHECK_ALLOCATIONS_SCRIPT ${cppreflectui_allocations_cmake_dir}/../tools/check_allocations.py
    CACHE INTERNAL "")

function(cppreflectui_allocation_sites target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "KNOWN" "")
  if(arg_UNPARSED_ARGUMENTS OR NOT arg_KNOWN)
    message(FATAL_ERROR "cppreflectui_allocation_sites(<target> KNOWN <known>)")
  endif()
  if(NOT TARGET ${target})
    message(FATAL_ERROR "cppreflectui_allocation_sites: there is no target ${target}")
  endif()
  # A rule that a program asked for is never skipped in silence.
  if(NOT Python3_Interpreter_FOUND)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
  endif()
  cmake_path(ABSOLUTE_PATH arg_KNOWN BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  set(stamp ${CMAKE_CURRENT_BINARY_DIR}/cppreflectui_allocations/${target}.stamp)
  add_custom_command(
    OUTPUT ${stamp}
    COMMAND Python3::Interpreter ${CPPREFLECTUI_CHECK_ALLOCATIONS_SCRIPT} --nm ${CMAKE_NM} --known ${arg_KNOWN}
            --stamp ${stamp} $<TARGET_OBJECTS:${target}>
    DEPENDS $<TARGET_OBJECTS:${target}> ${arg_KNOWN} ${CPPREFLECTUI_CHECK_ALLOCATIONS_SCRIPT}
    COMMENT "CppReflectUI: checking where ${target} allocates"
    COMMAND_EXPAND_LISTS
    VERBATIM)
  # As the includes: with Ninja only the link of an executable waits for the check. A static library has
  # no link of its own that CMake can hold back (it ignores LINK_DEPENDS), so it is checked after it is
  # built, with all, and with Ninja the link of what consumes it waits. Other generators cannot make a
  # target wait for a check of its own objects, so there every check is built with all, after the target.
  get_target_property(type ${target} TYPE)
  if(CMAKE_GENERATOR MATCHES "Ninja" AND type STREQUAL "EXECUTABLE")
    add_custom_target(${target}_cppreflectui_allocations DEPENDS ${stamp})
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${stamp})
  else()
    add_custom_target(${target}_cppreflectui_allocations ALL DEPENDS ${stamp})
    add_dependencies(${target}_cppreflectui_allocations ${target})
    if(CMAKE_GENERATOR MATCHES "Ninja" AND type STREQUAL "STATIC_LIBRARY")
      set_property(TARGET ${target} APPEND PROPERTY INTERFACE_LINK_DEPENDS ${stamp})
    endif()
  endif()
endfunction()
