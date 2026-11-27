# Сборка для IDE (CLion, Visual Studio, Qt Creator) и Windows
cmake_minimum_required(VERSION 3.10)
project(config_archive C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(archive_core STATIC
    src/event.c
    src/archive.c
    src/query.c
    src/textio.c
    src/ui.c
)
target_include_directories(archive_core PUBLIC include)

add_executable(config_archive src/main.c)
target_link_libraries(config_archive PRIVATE archive_core)

enable_testing()
add_executable(test_runner tests/test_main.c)
target_link_libraries(test_runner PRIVATE archive_core)
add_test(NAME unit_tests COMMAND test_runner)
