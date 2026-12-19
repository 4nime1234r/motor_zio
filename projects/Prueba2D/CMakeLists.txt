cmake_minimum_required(VERSION 3.20)
project(Prueba2D LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../.. engine)

add_executable(Prueba2D main.cpp)
zio_set_gui_app(Prueba2D)
target_link_libraries(Prueba2D PRIVATE zio::engine)
target_compile_options(Prueba2D PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
zio_enable_optimizations(Prueba2D)

foreach(imagen mosaicos.png heroe.png pelota.png caja.png)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${imagen} ${CMAKE_CURRENT_BINARY_DIR}/${imagen} COPYONLY)
endforeach()
