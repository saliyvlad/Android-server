cmake_minimum_required(VERSION 3.15)
project(AndroidServerCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ZEROMQ_ROOT "${CMAKE_SOURCE_DIR}/libs/zmq")
set(SDL3_ROOT "${CMAKE_SOURCE_DIR}/libs/SDL3")
set(SDL3_MINGW_ROOT "${SDL3_ROOT}/x86_64-w64-mingw32")
set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/imgui")
set(JSON_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/include")


find_path(ZEROMQ_INC NAMES zmq.h zmq.hpp PATHS ${ZEROMQ_ROOT}/include NO_DEFAULT_PATH)
find_library(ZEROMQ_LIB NAMES zmq libzmq PATHS ${ZEROMQ_ROOT}/lib NO_DEFAULT_PATH)

if(NOT ZEROMQ_INC OR NOT ZEROMQ_LIB)
    message(FATAL_ERROR "ZeroMQ not found! Check path: ${ZEROMQ_ROOT}")
endif()
message(STATUS "ZeroMQ found: ${ZEROMQ_LIB}")


find_path(SDL3_INC 
    NAMES SDL3/SDL.h 
    PATHS ${SDL3_MINGW_ROOT}/include 
    NO_DEFAULT_PATH
)

find_library(SDL3_LIB 
    NAMES SDL3 libSDL3 
    PATHS ${SDL3_MINGW_ROOT}/lib 
    NO_DEFAULT_PATH
)

if(NOT SDL3_INC)
    message(FATAL_ERROR "SDL3 headers not found!\nChecked: ${SDL3_MINGW_ROOT}/include")
endif()

if(NOT SDL3_LIB)
    message(FATAL_ERROR "SDL3 library not found!\nChecked: ${SDL3_MINGW_ROOT}/lib")
endif()

message(STATUS "SDL3 Include Root: ${SDL3_INC}")
message(STATUS "SDL3 Library: ${SDL3_LIB}")


if(EXISTS "${SDL3_MINGW_ROOT}/bin/SDL3.dll")
    set(SDL3_BIN_PATH "${SDL3_MINGW_ROOT}/bin")
else()
    set(SDL3_BIN_PATH "${SDL3_ROOT}/bin")
endif()


if(NOT EXISTS ${IMGUI_DIR}/imgui.cpp)
    message(FATAL_ERROR "ImGui sources not found in ${IMGUI_DIR}!")
endif()

if(NOT EXISTS "${IMGUI_DIR}/implot.cpp")
    message(FATAL_ERROR "Файл implot.cpp не найден в папке ${IMGUI_DIR}!\nПожалуйста, скачайте implot.cpp и положите его рядом с imgui.cpp")
endif()


set(IMGUI_SRCS
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
    ${IMGUI_DIR}/implot.cpp 
)


add_executable(server 
    src/main.cpp 
    ${IMGUI_SRCS}
)


target_include_directories(server PRIVATE 
    ${ZEROMQ_INC}
    ${SDL3_INC}
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${JSON_INCLUDE_DIR}
)


target_link_libraries(server PRIVATE 
    ${ZEROMQ_LIB}
    ${SDL3_LIB}
    
    
    opengl32
    mingw32
    gdi32
    imm32
    ole32
    oleaut32
    version
    uuid
    winmm
    setupapi
    ws2_32        
    iphlpapi      
)


add_custom_command(TARGET server POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${ZEROMQ_ROOT}/bin/libzmq.dll"
    "${SDL3_BIN_PATH}/SDL3.dll"
    $<TARGET_FILE_DIR:server>
)