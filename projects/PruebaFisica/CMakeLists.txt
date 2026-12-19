cmake_minimum_required(VERSION 3.20)
project(PruebaFisica LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../.. engine)

add_executable(PruebaFisica main.cpp)
zio_set_gui_app(PruebaFisica)
target_link_libraries(PruebaFisica PRIVATE zio::engine)
target_compile_options(PruebaFisica PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
zio_enable_optimizations(PruebaFisica)
