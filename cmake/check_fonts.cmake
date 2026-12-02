# Checks at build time that every font that a program names has a file that draws it
# (include/crui/look.hpp, crui::font_of): "main.cpp:12: the font 'text.title' has no file that draws
# it. Add font_text_title.cpp with ...", and every picture that it names has a file that defines it
# (include/crui/image.hpp, crui::image_of). Without it the link says it, with the mangled name of a
# variable template.
#
# Every executable that links CppReflectUI gets the check with no line of its own, as the includes do
# (cmake/check_includes.cmake): the files of the executable and of the libraries it links, and the
# files they include with quotes. A library that draws fonts says which, in the property
# CPPREFLECTUI_FONTS of its target (the names of the typography tokens); one that defines pictures, in
# CPPREFLECTUI_IMAGES. CPPREFLECTUI_CHECK_FONTS=OFF and CPPREFLECTUI_CHECK_IMAGES=OFF turn each check off;
# cppreflectui_check_fonts(target) checks one target, also with both options off.

option(CPPREFLECTUI_CHECK_FONTS "Check at build time that every font that a program names has a file that draws it" ON)
option(CPPREFLECTUI_CHECK_IMAGES "Check at build time that every picture that a program names has a file that defines it" ON)

cmake_path(ABSOLUTE_PATH CMAKE_CURRENT_LIST_DIR NORMALIZE OUTPUT_VARIABLE cppreflectui_fonts_cmake_dir)
set(CPPREFLECTUI_CHECK_FONTS_SCRIPT ${cppreflectui_fonts_cmake_dir}/../tools/check_fonts.py CACHE INTERNAL "")

# The source files, the drawn fonts and the defined pictures of `target` and of every target it links,
# in `files`, `fonts` and `images`.
function(cppreflectui_fonts_inputs target files fonts images)
  set(all_files)
  set(all_fonts)
  set(all_images)
  set(todo ${target})
  set(seen)
  while(todo)
    list(POP_FRONT todo current)
    if(current IN_LIST seen OR NOT TARGET ${current})
      continue()
    endif()
    list(APPEND seen ${current})
    get_target_property(aliased ${current} ALIASED_TARGET)
    if(aliased)
      set(current ${aliased})
    endif()
    get_target_property(imported ${current} IMPORTED)
    get_target_property(type ${current} TYPE)
    get_target_property(drawn ${current} CPPREFLECTUI_FONTS)
    if(drawn)
      list(APPEND all_fonts ${drawn})
    endif()
    get_target_property(pictures ${current} CPPREFLECTUI_IMAGES)
    if(pictures)
      list(APPEND all_images ${pictures})
    endif()
    if(NOT imported AND type MATCHES "^(EXECUTABLE|STATIC_LIBRARY|SHARED_LIBRARY|OBJECT_LIBRARY)$")
      cppreflectui_sources_to_check(${current} own)
      list(APPEND all_files ${own})
    endif()
    set(links)
    if(NOT type STREQUAL "INTERFACE_LIBRARY")
      get_target_property(direct ${current} LINK_LIBRARIES)
      if(direct)
        list(APPEND links ${direct})
      endif()
    endif()
    get_target_property(interface ${current} INTERFACE_LINK_LIBRARIES)
    if(interface)
      list(APPEND links ${interface})
    endif()
    foreach(link IN LISTS links)
      string(REGEX REPLACE "^\\$<LINK_ONLY:(.*)>$" "\\1" link "${link}")
      if(NOT link MATCHES "\\$<")
        list(APPEND todo ${link})
      endif()
    endforeach()
  endwhile()
  set(${files} ${all_files} PARENT_SCOPE)
  set(${fonts} ${all_fonts} PARENT_SCOPE)
  set(${images} ${all_images} PARENT_SCOPE)
endfunction()

function(cppreflectui_check_fonts target)
  if(NOT Python3_Interpreter_FOUND)
    find_package(Python3 COMPONENTS Interpreter QUIET)
  endif()
  if(NOT Python3_Interpreter_FOUND)
    message(STATUS "CppReflectUI: no Python, so the fonts of ${target} are not checked")
    return()
  endif()
  get_target_property(done ${target} CPPREFLECTUI_FONTS_CHECKED)
  if(done)
    return()
  endif()
  set_target_properties(${target} PROPERTIES CPPREFLECTUI_FONTS_CHECKED ON)
  cppreflectui_fonts_inputs(${target} files fonts images)
  if(NOT files)
    return()
  endif()
  set(defined)
  foreach(font IN LISTS fonts)
    list(APPEND defined --defined ${font})
  endforeach()
  foreach(image IN LISTS images)
    list(APPEND defined --defined-image ${image})
  endforeach()
  # With both options off, a call of cppreflectui_check_fonts(target) checks both kinds.
  if(CPPREFLECTUI_CHECK_FONTS AND NOT CPPREFLECTUI_CHECK_IMAGES)
    list(APPEND defined --no-images)
  elseif(CPPREFLECTUI_CHECK_IMAGES AND NOT CPPREFLECTUI_CHECK_FONTS)
    list(APPEND defined --no-fonts)
  endif()
  cppreflectui_include_directories(${target} include_flags)
  set(stamp ${CMAKE_BINARY_DIR}/cppreflectui_fonts/${target}.stamp)
  add_custom_command(
    OUTPUT ${stamp}
    COMMAND Python3::Interpreter ${CPPREFLECTUI_CHECK_FONTS_SCRIPT} ${defined} --build ${stamp} ${stamp}.d ${include_flags} ${files}
    DEPENDS ${files} ${CPPREFLECTUI_CHECK_FONTS_SCRIPT}
    DEPFILE ${stamp}.d
    COMMENT "CppReflectUI: checking the fonts and pictures of ${target}"
    VERBATIM)
  add_custom_target(${target}_cppreflectui_fonts DEPENDS ${stamp})
  # As the includes: with Ninja only the link waits for the check.
  if(CMAKE_GENERATOR MATCHES "Ninja")
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${stamp})
  else()
    add_dependencies(${target} ${target}_cppreflectui_fonts)
  endif()
endfunction()

function(cppreflectui_check_fonts_in directory)
  get_property(targets DIRECTORY ${directory} PROPERTY BUILDSYSTEM_TARGETS)
  foreach(target IN LISTS targets)
    get_target_property(type ${target} TYPE)
    get_target_property(imported ${target} IMPORTED)
    if(imported OR NOT type STREQUAL "EXECUTABLE")
      continue()
    endif()
    cppreflectui_links_cppreflectui(${target} links)
    if(links)
      cppreflectui_check_fonts(${target})
    endif()
  endforeach()
  get_property(children DIRECTORY ${directory} PROPERTY SUBDIRECTORIES)
  foreach(child IN LISTS children)
    cppreflectui_check_fonts_in(${child})
  endforeach()
endfunction()

function(cppreflectui_check_all_fonts)
  cppreflectui_check_fonts_in(${CMAKE_SOURCE_DIR})
endfunction()

if(CPPREFLECTUI_CHECK_FONTS OR CPPREFLECTUI_CHECK_IMAGES)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} CALL cppreflectui_check_all_fonts)
endif()
