# SPDX-License-Identifier: Apache-2.0
#
# mikrosdk_click(<name> [EXAMPLE])
#
# Adds the MIKROE Click library <name> (folder name in mikrosdk_click_v2/clicks,
# e.g. "ipsdisplay2") to the build. With EXAMPLE, also compiles the click's
# official example/main.c as the application, unmodified.
#
# Sources are looked up in this order:
#   1. -DMIKROSDK_CLICKS_DIR=<path to a mikrosdk_click_v2 clone>   (or env var)
#   2. <repo>/clicks/mikrosdk_click_v2  (auto-fetched with scripts/fetch_click.py)

set(MIKROSDK_CLICK_CMAKE_DIR ${CMAKE_CURRENT_LIST_DIR} CACHE INTERNAL "")

# Third-party code written for NECTO's compilers: keep GCC 14's stricter
# legacy checks as warnings instead of errors, and silence noise.
set(MIKROSDK_CLICK_COMPILE_OPTIONS
  -Wno-unused-variable -Wno-unused-but-set-variable
  -Wno-error=incompatible-pointer-types -Wno-error=int-conversion
  -Wno-error=implicit-function-declaration
  CACHE INTERNAL "")

# The library folder of a click: lib_<name>, but lib_c<name> when the name starts with a digit
# (clicks/3dhall9/lib_c3dhall9) and lib_co2 for co_2. A click has exactly one.
function(mikrosdk_click_library root out)
  file(GLOB dirs LIST_DIRECTORIES true ${root}/lib_*)
  if(dirs)
    list(GET dirs 0 dirs)
  endif()
  set(${out} "${dirs}" PARENT_SCOPE)
endfunction()

# Build every target of a subdirectory with Zephyr's flags and headers.
function(mikrosdk_click_setup_targets dir)
  get_property(targets DIRECTORY ${dir} PROPERTY BUILDSYSTEM_TARGETS)
  foreach(target IN LISTS targets)
    get_target_property(type ${target} TYPE)
    if(type STREQUAL "STATIC_LIBRARY")
      target_link_libraries(${target} PUBLIC zephyr_interface)
      target_compile_options(${target} PRIVATE ${MIKROSDK_CLICK_COMPILE_OPTIONS})
      add_dependencies(${target} zephyr_generated_headers)
    endif()
  endforeach()
  get_property(subdirs DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
  foreach(subdir IN LISTS subdirs)
    mikrosdk_click_setup_targets(${subdir})
  endforeach()
endfunction()

function(mikrosdk_click name)
  cmake_parse_arguments(ARG "EXAMPLE" "" "" ${ARGN})

  if(NOT MIKROSDK_CLICKS_DIR AND DEFINED ENV{MIKROSDK_CLICKS_DIR})
    set(MIKROSDK_CLICKS_DIR $ENV{MIKROSDK_CLICKS_DIR})
  endif()
  if(NOT MIKROSDK_CLICKS_DIR)
    set(MIKROSDK_CLICKS_DIR ${CLICKABLE_ZEPHYR_ROOT}/clicks/mikrosdk_click_v2)
  endif()
  set(root ${MIKROSDK_CLICKS_DIR}/clicks/${name})

  mikrosdk_click_library(${root} lib)
  if(NOT lib)
    message(STATUS "mikroSDK: fetching click '${name}'...")
    execute_process(
      COMMAND ${PYTHON_EXECUTABLE} ${CLICKABLE_ZEPHYR_ROOT}/scripts/fetch_click.py
              ${name} --repo-dir ${MIKROSDK_CLICKS_DIR})
    mikrosdk_click_library(${root} lib)
    if(NOT lib)
      message(FATAL_ERROR "mikroSDK: could not get click library '${name}'")
    endif()
  endif()

  file(GLOB srcs ${lib}/src/*.c)
  file(GLOB_RECURSE all_srcs ${lib}/*.c)
  list(LENGTH srcs n_srcs)
  list(LENGTH all_srcs n_all_srcs)
  if(n_srcs EQUAL n_all_srcs OR NOT EXISTS ${lib}/CMakeLists.txt)
    # Plain static library linked into `app` (zephyr_library() would be too late
    # here: Zephyr collects its own libraries before the app CMakeLists runs).
    add_library(click_${name} STATIC ${srcs})
    target_include_directories(click_${name} PUBLIC ${lib}/include)
    target_link_libraries(click_${name} PUBLIC zephyr_interface)
    target_compile_options(click_${name} PRIVATE ${MIKROSDK_CLICK_COMPILE_OPTIONS})
    # Zephyr's generated headers (devicetree, heap_constants.h, ...) must exist before the
    # library compiles; a plain add_library() does not wait for them on its own.
    add_dependencies(click_${name} zephyr_generated_headers)
    # mikroC's math.h has PI; a few Clicks count on it.
    target_compile_definitions(click_${name} PRIVATE PI=3.14159265358979)
    set(target click_${name})
  else()
    # A Click with vendor code below src/ (soniclib, LR1110, RFAL): only its own CMakeLists.txt
    # knows which files, defines and include folders belong to the build. The variables and
    # packages NECTO gives it come from here and from cmake/click_packages/.
    get_filename_component(target ${lib} NAME)
    set(TOOLCHAIN_LANGUAGE GNU)
    set(CORE_NAME zephyr)
    set(MCU_NAME zephyr)
    list(PREPEND CMAKE_PREFIX_PATH ${MIKROSDK_CLICK_CMAKE_DIR}/click_packages)
    add_subdirectory(${lib} ${CMAKE_CURRENT_BINARY_DIR}/click_${name})
    mikrosdk_click_setup_targets(${lib})
  endif()
  target_link_libraries(app PRIVATE ${target})

  if(ARG_EXAMPLE)
    target_sources(app PRIVATE ${root}/example/main.c)
    # The example is NECTO-era code too: same relaxed checks as the library. Some examples have
    # a global `time` (rtc4, ecg2, eeg, emg), which Zephyr's libc defines as a function.
    set_source_files_properties(${root}/example/main.c PROPERTIES COMPILE_OPTIONS
      "-Wno-error=incompatible-pointer-types;-Wno-error=int-conversion;-Wno-error=implicit-function-declaration;-Dtime=example_time")
  endif()
  message(STATUS "mikroSDK: click '${name}' from ${root}")
endfunction()
