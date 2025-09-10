cmake_minimum_required(VERSION 3.10)
project(ascii_encoder)

find_package(OpenCV REQUIRED)
add_executable(ascii_encoder main.cpp)
target_link_libraries(ascii_encoder ${OpenCV_LIBS})
