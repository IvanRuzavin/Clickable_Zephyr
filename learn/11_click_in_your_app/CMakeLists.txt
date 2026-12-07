cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(click_in_your_app)
target_sources(app PRIVATE src/main.c)

# Bring in the MIKROE click library (fetched from GitHub on first build).
# Without EXAMPLE: only the library, YOUR main.c is the application.
mikrosdk_click(ipsdisplay2)
