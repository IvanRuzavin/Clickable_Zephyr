# Builds the OFFICIAL mikroSDK example of any click, unmodified, on Zephyr.
#   west build -b mikroe_clicker_4_stm32f407vg samples/click_example -- -DCLICK=ipsdisplay2
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(click_example)

if(NOT CLICK)
  set(CLICK ipsdisplay2)
endif()
mikrosdk_click(${CLICK} EXAMPLE)
