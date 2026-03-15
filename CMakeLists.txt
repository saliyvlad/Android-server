cmake_minimum_required(VERSION 3.15)
project(AndroidServerCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- ПУТИ К БИБЛИОТЕКАМ (ОБНОВЛЕНЫ ПОД ТВОЮ СТРУКТУРУ) ---
set(ZEROMQ_ROOT "${CMAKE_SOURCE_DIR}/libs/zmq")

# Путь теперь ведет прямо в папку SDL3, а внутри уже ищем mingw-подпапку
set(SDL3_ROOT "${CMAKE_SOURCE_DIR}/libs/SDL3") 
set(SDL3_MINGW_ROOT "${SDL3_ROOT}/x86_64-w64-mingw32")

set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/imgui")
set(JSON_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/include")

# ==========================================
# 1. ZeroMQ
# ==========================================
find_path(ZEROMQ_INC NAMES zmq.h zmq.hpp PATHS ${ZEROMQ_ROOT}/include NO_DEFAULT_PATH)
find_library(ZEROMQ_LIB NAMES zmq libzmq PATHS ${ZEROMQ_ROOT}/lib NO_DEFAULT_PATH)

if(NOT ZEROMQ_INC OR NOT ZEROMQ_LIB)
    message(FATAL_ERROR "ZeroMQ not found! Check path: ${ZEROMQ_ROOT}")
endif()
message(STATUS "ZeroMQ found: ${ZEROMQ_LIB}")

# ==========================================
# 2. SDL 3 (ИСПРАВЛЕННЫЙ ПУТЬ)
# ==========================================
set(SDL3_BASE_ROOT "${CMAKE_SOURCE_DIR}/libs/SDL3")
set(SDL3_MINGW_ROOT "${SDL3_BASE_ROOT}/x86_64-w64-mingw32")

# Ищем заголовки.
# ВАЖНО: Ищем файл "SDL3/SDL.h", но путь указываем до родительской папки "include".
# Чтобы компилятор получил флаг: -I.../libs/SDL3/x86_64-w64-mingw32/include
find_path(SDL3_INC 
    NAMES SDL3/SDL.h 
    PATHS ${SDL3_MINGW_ROOT}/include 
    NO_DEFAULT_PATH
)

# Ищем библиотеку
find_library(SDL3_LIB 
    NAMES SDL3 libSDL3 
    PATHS ${SDL3_MINGW_ROOT}/lib 
    NO_DEFAULT_PATH
)

if(NOT SDL3_INC)
    message(FATAL_ERROR "SDL3 headers not found!\nChecked: ${SDL3_MINGW_ROOT}/include\nEnsure folder 'SDL3' exists inside 'include' and contains SDL.h.")
endif()

if(NOT SDL3_LIB)
    message(FATAL_ERROR "SDL3 library not found!\nChecked: ${SDL3_MINGW_ROOT}/lib")
endif()

message(STATUS "SDL3 Include Root: ${SDL3_INC}")
message(STATUS "SDL3 Library: ${SDL3_LIB}")

# Путь к DLL для копирования
if(EXISTS "${SDL3_MINGW_ROOT}/bin/SDL3.dll")
    set(SDL3_BIN_PATH "${SDL3_MINGW_ROOT}/bin")
else()
    set(SDL3_BIN_PATH "${SDL3_BASE_ROOT}/bin")
endif()

# ==========================================
# 3. ImGui (Проверка бэкенда SDL3)
# ==========================================
if(NOT EXISTS ${IMGUI_DIR}/imgui.cpp)
    message(FATAL_ERROR "ImGui sources not found in ${IMGUI_DIR}!")
endif()

if(NOT EXISTS "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp")
    message(FATAL_ERROR "Для работы с SDL3 необходим файл imgui_impl_sdl3.cpp!\nПожалуйста, обновите папку 'imgui' свежей версией с GitHub.")
endif()

# Сборка исходников ImGui
file(GLOB IMGUI_SRCS 
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/imgui_demo.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
)

# ==========================================
# Создание исполняемого файла
# ==========================================
add_executable(server 
    src/main.cpp 
    ${IMGUI_SRCS}
)

# Подключение заголовочных файлов
target_include_directories(server PRIVATE 
    ${ZEROMQ_INC}
    ${SDL3_INC}       # Путь уже ведет к правильной папке include
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${JSON_INCLUDE_DIR}
)

# Линковка библиотек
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
    ws2_32        # <--- ДОБАВЬ ЭТУ СТРОКУ
    iphlpapi
)

# ==========================================
# Копирование DLL при сборке
# ==========================================
# Копируем DLL из папки bin внутри mingw структуры
# Копирование DLL при сборке
add_custom_command(TARGET server POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${ZEROMQ_ROOT}/bin/libzmq.dll"
    "${SDL3_BIN_PATH}/SDL3.dll"
    $<TARGET_FILE_DIR:server>
)