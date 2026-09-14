cmake_minimum_required(VERSION 3.10)
project(host_apps)

find_package(MAVSDK REQUIRED)
find_package(OpenCV REQUIRED)

set(ONNXRUNTIME_ROOT ${CMAKE_SOURCE_DIR}/onnxruntime)

# add_executable(host_receiver playground/host_receiver.cpp)
# target_link_libraries(host_receiver ${OpenCV_LIBS})

# add_executable(onnx_test playground/onnx_test.cpp)
# target_include_directories(onnx_test PRIVATE ${ONNXRUNTIME_ROOT}/include)
# target_link_directories(onnx_test PRIVATE ${ONNXRUNTIME_ROOT}/lib)
# target_link_libraries(onnx_test onnxruntime ${OpenCV_LIBS})

# add_executable(pilot_app playground/pilot_app.cpp)
# target_include_directories(pilot_app PRIVATE ${ONNXRUNTIME_ROOT}/include)
# target_link_directories(pilot_app PRIVATE ${ONNXRUNTIME_ROOT}/lib)
# target_link_libraries(pilot_app MAVSDK::mavsdk onnxruntime ${OpenCV_LIBS} pthread)

add_executable(pilot_app_tui
    src/main.cpp
    src/threads/vision/vision.cpp
    src/threads/vision/tracker/tracker.cpp
    src/threads/tui/tui.cpp
    src/threads/navigation/navigation.cpp
    src/threads/gyro_link/gyro_link.cpp
)
target_include_directories(pilot_app_tui PRIVATE ${ONNXRUNTIME_ROOT}/include src)
target_link_directories(pilot_app_tui PRIVATE ${ONNXRUNTIME_ROOT}/lib)
target_link_libraries(pilot_app_tui MAVSDK::mavsdk onnxruntime ${OpenCV_LIBS} pthread)