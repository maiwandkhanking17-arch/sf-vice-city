cmake_minimum_required(VERSION 3.22)
project(sf_vice_city_3d C CXX)
set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(
  raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.5
)
set(PLATFORM "Android" CACHE STRING "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

add_library(main SHARED src/main.cpp)
target_link_libraries(main raylib android log EGL GLESv2 OpenSLES)
target_link_options(main PRIVATE "-u" "ANativeActivity_onCreate")
