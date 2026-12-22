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

function(mikrosdk_click name)
  cmake_parse_arguments(ARG "EXAMPLE" "" "" ${ARGN})

  if(NOT MIKROSDK_CLICKS_DIR AND DEFINED ENV{MIKROSDK_CLICKS_DIR})
    set(MIKROSDK_CLICKS_DIR $ENV{MIKROSDK_CLICKS_DIR})
  endif()
  if(NOT MIKROSDK_CLICKS_DIR)
    set(MIKROSDK_CLICKS_DIR ${CLICKABLE_ZEPHYR_ROOT}/clicks/mikrosdk_click_v2)
  endif()
  set(root ${MIKROSDK_CLICKS_DIR}/clicks/${name})

  if(NOT EXISTS ${root}/lib_${name})
    message(STATUS "mikroSDK: fetching click '${name}'...")
    execute_process(
      COMMAND ${PYTHON_EXECUTABLE} ${CLICKABLE_ZEPHYR_ROOT}/scripts/fetch_click.py
              ${name} --repo-dir ${MIKROSDK_CLICKS_DIR}
      RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0 OR NOT EXISTS ${root}/lib_${name})
      message(FATAL_ERROR "mikroSDK: could not get click library '${name}'")
    endif()
  endif()

  file(GLOB srcs ${root}/lib_${name}/src/*.c)
  # Plain static library linked into `app` (zephyr_library() would be too late
  # here: Zephyr collects its own libraries before the app CMakeLists runs).
  add_library(click_${name} STATIC ${srcs})
  target_include_directories(click_${name} PUBLIC ${root}/lib_${name}/include)
  target_link_libraries(click_${name} PUBLIC zephyr_interface)
  # Third-party code written for NECTO's compilers: keep GCC 14's stricter
  # legacy checks as warnings instead of errors, and silence noise.
  target_compile_options(click_${name} PRIVATE
    -Wno-unused-variable -Wno-unused-but-set-variable
    -Wno-error=incompatible-pointer-types -Wno-error=int-conversion
    -Wno-error=implicit-function-declaration)
  target_link_libraries(app PRIVATE click_${name})
  # Zephyr's generated headers (devicetree, heap_constants.h, ...) must exist before the
  # library compiles; a plain add_library() does not wait for them on its own.
  add_dependencies(click_${name} zephyr_generated_headers)

  if(ARG_EXAMPLE)
    target_sources(app PRIVATE ${root}/example/main.c)
    # The example is NECTO-era code too: same relaxed checks as the library.
    set_source_files_properties(${root}/example/main.c PROPERTIES COMPILE_OPTIONS
      "-Wno-error=incompatible-pointer-types;-Wno-error=int-conversion;-Wno-error=implicit-function-declaration")
  endif()
  message(STATUS "mikroSDK: click '${name}' from ${root}")
endfunction()
