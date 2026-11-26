# TODO: Define an alarm_logic STATIC library using src/alarm_logic.cpp.
# TODO: Expose include/ to consumers using PUBLIC include directories.
# TODO: Require C++17 for consumers of the public header if needed.

add_library(alarm_logic STATIC src/alarm_logic.cpp)
target_include_directories(alarm_logic PUBLIC include)
target_compile_features(alarm_logic PUBLIC cxx_std_17)