# Cross-compiles for an Arm Cortex-M4 with arm-none-eabi GCC 16 and the libraries that
# tools/arm-toolchain.sh builds. Used by the preset arm-m4:
#   tools/arm-toolchain.sh build/_tools/arm
#   cmake --preset arm-m4 && cmake --build --preset arm-m4
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Where tools/arm-toolchain.sh put newlib and libstdc++.
if(NOT DEFINED CPPREFLECTUI_ARM_SYSROOT)
  if(DEFINED ENV{CPPREFLECTUI_ARM_SYSROOT})
    set(CPPREFLECTUI_ARM_SYSROOT "$ENV{CPPREFLECTUI_ARM_SYSROOT}")
  else()
    set(CPPREFLECTUI_ARM_SYSROOT "${CMAKE_CURRENT_LIST_DIR}/../../build/_tools/arm/arm-none-eabi")
  endif()
endif()
get_filename_component(CPPREFLECTUI_ARM_SYSROOT "${CPPREFLECTUI_ARM_SYSROOT}" ABSOLUTE)
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES CPPREFLECTUI_ARM_SYSROOT)

set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
# A bare-metal program cannot be linked without start-up code: try compiling only.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(arm_cpu "-mcpu=cortex-m4 -mthumb")
set(arm_c "-isystem ${CPPREFLECTUI_ARM_SYSROOT}/include -B${CPPREFLECTUI_ARM_SYSROOT}/lib/")
set(arm_cxx "-isystem ${CPPREFLECTUI_ARM_SYSROOT}/include/c++/16.2.0 -isystem ${CPPREFLECTUI_ARM_SYSROOT}/include/c++/16.2.0/arm-none-eabi")
# GCC bug 128870: -Os turns on -fdeclone-ctor-dtor, and GCC 16.2 then rejects valid consteval code at random. Remove with GCC 16.3.
set(arm_declone "-fno-declone-ctor-dtor")
set(CMAKE_C_FLAGS_INIT "${arm_cpu} ${arm_c} -ffunction-sections -fdata-sections")
# Contracts stay on and stop the program at once, with no message (docs/research/size-vs-c.md, section 2):
# enforce keeps the text of each check in RAM, quick_enforce keeps none and costs 364 bytes of flash over no checks.
set(arm_contracts "-fcontract-evaluation-semantic=quick_enforce")
# The order matters: the C++ headers come before the C ones.
set(CMAKE_CXX_FLAGS_INIT "${arm_cpu} ${arm_cxx} ${arm_c} -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti ${arm_declone} ${arm_contracts}")
# quick_enforce calls std::terminate, which links libstdc++'s exception run-time (10 KB, and __cxa_throw, which
# tools/arm-run.sh refuses). With no exceptions terminate has nothing to do but stop: it becomes newlib's abort.
# Outside the standard (terminate is no replaceable function), so it is the bare-metal toolchain's, not the library's.
set(arm_terminate "-Wl,--defsym=_ZSt9terminatev=abort")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-L${CPPREFLECTUI_ARM_SYSROOT}/lib --specs=rdimon.specs -nostartfiles -Wl,--gc-sections ${arm_terminate}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
