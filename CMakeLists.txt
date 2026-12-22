# # script to run this file:
# # cmake -S . -B build
# # cd build && make
# # or cmake --build build

# cmake_minimum_required(VERSION 4.3.2)

# project(gbemu)

# set(CMAKE_CXX_STANDARD 17)
# set(CMAKE_CXX_STANDARD_REQUIRED ON)

# # include header files
# include_directories(include)


# # Find SDL2 (installed via Homebrew)
# find_package(SDL2 REQUIRED)

# # Find Native File Dialog (manual since pkg-config was annoying)
# find_path(NFD_INCLUDE_DIR nfd.h PATHS /opt/homebrew/include)
# find_library(NFD_LIBRARY nfd PATHS /opt/homebrew/lib)

# # used to use testing, but has been deprecated TODO remove this section
# # Find Catch2 (for testing)
# # find_package(Catch2 3 REQUIRED)
# # # These tests can use the Catch2-provided main
# # add_executable(tests 
# #     test/test.cpp
# #     src/cpu.cpp
# #     src/apu.cpp
# #     src/channel.cpp
# #     src/mmu.cpp)
# # target_link_libraries(tests PRIVATE Catch2::Catch2WithMain)

# # nlohmann json package
# find_package(nlohmann_json REQUIRED)


# # Source files
# file(GLOB SRC_FILES src/*.cpp)

# # dear imgui
# set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/external/imgui)

# set(IMGUI_SOURCES
#     ${IMGUI_DIR}/imgui.cpp
#     ${IMGUI_DIR}/imgui_draw.cpp
#     ${IMGUI_DIR}/imgui_tables.cpp
#     ${IMGUI_DIR}/imgui_widgets.cpp
#     # Optional while developing
#     ${IMGUI_DIR}/imgui_demo.cpp

#     ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
#     ${IMGUI_DIR}/backends/imgui_impl_sdlrenderer2.cpp
# )

# add_executable(${PROJECT_NAME}
#     ${SRC_FILES}
#     ${IMGUI_SOURCES})
# # ---
# target_compile_options(${PROJECT_NAME} PRIVATE -fsanitize=address)
# target_link_options(${PROJECT_NAME} PRIVATE -fsanitize=address)
# # ---

# # Link libraries
# target_include_directories(${PROJECT_NAME} PRIVATE 
#     ${SDL2_INCLUDE_DIRS}
#     ${IMGUI_DIR}
#     ${IMGUI_DIR}/backends
# )

# target_link_libraries(${PROJECT_NAME}
#     ${SDL2_LIBRARIES}
#     ${NFD_LIBRARY}
#     nlohmann_json::nlohmann_json
# )
# # run OS level check on libraries
# if(APPLE)
#     target_link_libraries(${PROJECT_NAME} "-framework AppKit")
# endif()


# Build:
#   cmake -S . -B build
#   cmake --build build
#
# Windows (vcpkg), add to the first command:
#   -DCMAKE_TOOLCHAIN_FILE=C:/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake
#
# AddressSanitizer: add -DENABLE_ASAN=ON

cmake_minimum_required(VERSION 3.20)
project(gbemu LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(ENABLE_ASAN "Enable AddressSanitizer" OFF)

# Dependencies
find_package(SDL2 CONFIG REQUIRED)
find_package(nfd CONFIG REQUIRED)          # nativefiledialog-extended
find_package(nlohmann_json CONFIG REQUIRED)

# Sources
file(GLOB SRC_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/src/*.cpp)

set(IMGUI_DIR ${PROJECT_SOURCE_DIR}/external/imgui)
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdlrenderer2.cpp
)

add_executable(${PROJECT_NAME} ${SRC_FILES} ${IMGUI_SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    $<TARGET_NAME_IF_EXISTS:SDL2::SDL2main>
    $<IF:$<TARGET_EXISTS:SDL2::SDL2>,SDL2::SDL2,SDL2::SDL2-static>
    nfd::nfd
    nlohmann_json::nlohmann_json
)

if(ENABLE_ASAN)
    if(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE /fsanitize=address)
    else()
        target_compile_options(${PROJECT_NAME} PRIVATE -fsanitize=address)
        target_link_options(${PROJECT_NAME} PRIVATE -fsanitize=address)
    endif()
endif()