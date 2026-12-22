# SPDX-License-Identifier: Apache-2.0
# The mikroSDK layer is part of zephyr_interface, so the packages a Click library's own
# CMakeLists.txt finds are empty targets.
if(NOT TARGET ${CMAKE_FIND_PACKAGE_NAME})
  add_library(${CMAKE_FIND_PACKAGE_NAME} INTERFACE IMPORTED GLOBAL)
endif()
