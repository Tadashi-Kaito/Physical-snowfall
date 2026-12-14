cmake_minimum_required(VERSION 3.22)
project(PhysicalSnowCore LANGUAGES CXX)

add_library(PhysicalSnowCore SHARED src/snow_core.cpp)
target_compile_features(PhysicalSnowCore PRIVATE cxx_std_17)
target_compile_options(PhysicalSnowCore PRIVATE -O2 -fvisibility=hidden -ffunction-sections -fdata-sections -Wall -Wextra)
target_link_options(PhysicalSnowCore PRIVATE -Wl,--gc-sections)
set_target_properties(PhysicalSnowCore PROPERTIES OUTPUT_NAME "PhysicalSnowCore")
