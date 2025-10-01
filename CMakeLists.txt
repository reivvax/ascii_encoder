cmake_minimum_required(VERSION 3.10)
project(ascii_encoder)

include(FetchContent)
FetchContent_Declare(
  cxxopts
  GIT_REPOSITORY https://github.com/jarro2783/cxxopts.git
  GIT_TAG v3.2.1
)
FetchContent_MakeAvailable(cxxopts)

find_package(OpenCV REQUIRED)
add_executable(ascii_encoder main.cpp)
target_link_libraries(ascii_encoder ${OpenCV_LIBS} cxxopts)
