cmake_minimum_required(VERSION 3.16)

project(Reference-DB LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI
    GIT_TAG v7.0.3
)

FetchContent_MakeAvailable(ftxui)

add_executable(Reference-DB
    src/main.cpp
    src/DirectFileTable.cpp
    src/TableService.cpp
    src/ConsoleApp.cpp
    include/DirectFileTable.h
    include/TableService.h
    include/ConsoleApp.h
)

target_include_directories(Reference-DB PRIVATE include)

target_link_libraries(Reference-DB PRIVATE
    ftxui::screen
    ftxui::dom
    ftxui::component
)

if(MSVC)
    target_compile_options(Reference-DB PRIVATE /utf-8)
elseif(MINGW)
    target_compile_options(Reference-DB PRIVATE
        -finput-charset=UTF-8
        -fexec-charset=UTF-8
    )
endif()
