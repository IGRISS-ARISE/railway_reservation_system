cmake_minimum_required(VERSION 3.16)
project(RailwayReservationSystem VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(railway main.cpp)

if(MSVC)
    target_compile_options(railway PRIVATE /W4 /utf-8)
else()
    target_compile_options(railway PRIVATE -Wall -Wextra)
endif()
