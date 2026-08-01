cmake_minimum_required(VERSION 3.10)
project(relay)

find_package(gz-transport13 REQUIRED)
find_package(gz-msgs10 REQUIRED)
find_package(OpenCV REQUIRED)

add_executable(relay relay.cpp)
target_link_libraries(relay gz-transport13::gz-transport13 gz-msgs10::gz-msgs10 ${OpenCV_LIBS})