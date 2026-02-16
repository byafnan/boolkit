cmake_minimum_required(VERSION 3.16)
project(boolkit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -pedantic)
endif()

add_library(boolkit_lib src/boolkit.cpp)
target_include_directories(boolkit_lib PUBLIC src)

add_executable(boolkit src/main.cpp)
target_link_libraries(boolkit PRIVATE boolkit_lib)

enable_testing()
add_executable(boolkit_tests tests/tests.cpp)
target_link_libraries(boolkit_tests PRIVATE boolkit_lib)
add_test(NAME boolkit_tests COMMAND boolkit_tests)
