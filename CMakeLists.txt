cmake_minimum_required(VERSION 3.24)
project(PolarExpressRecomp C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)

# build.sh fills in both of these.
set(GBARECOMP_ROOT "" CACHE PATH "Patched gbarecomp checkout")
set(PE_GENERATED "" CACHE PATH "Folder holding the generated cart/ and bios/ code")

set(GBARECOMP_GENERATED_BIOS_DIR "${PE_GENERATED}/bios" CACHE PATH "" FORCE)
add_subdirectory("${GBARECOMP_ROOT}" gbarecomp EXCLUDE_FROM_ALL)
gbarecomp_collect_generated_sources(GAME_SOURCES DIRECTORY "${PE_GENERATED}/cart/generated")

add_executable(PolarExpress src/main.cpp src/widescreen.cpp src/joystick.cpp ${GAME_SOURCES})
target_include_directories(PolarExpress PRIVATE src "${PE_GENERATED}/cart/generated" ${SDL2_INCLUDE_DIR})
gbarecomp_target_runtime(PolarExpress)
target_link_libraries(PolarExpress PRIVATE ${SDL2_LIBRARY})
if(WIN32)
    target_link_options(PolarExpress PRIVATE -static)
    gbarecomp_target_link_host_stack(PolarExpress PRIVATE)
endif()
