# Top-level CMake for the clickable_zephyr Zephyr module.
add_subdirectory_ifdef(CONFIG_MIKROSDK mikrosdk)
