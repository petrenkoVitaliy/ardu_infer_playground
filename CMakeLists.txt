cmake_minimum_required(VERSION 3.10)
project(host_apps)

find_package(MAVSDK REQUIRED)
find_package(OpenCV REQUIRED)

set(ONNXRUNTIME_ROOT ${CMAKE_SOURCE_DIR}/onnxruntime)

add_executable(mavsdk_test1 main.cpp)
target_link_libraries(mavsdk_test1 MAVSDK::mavsdk)

add_executable(host_receiver host_receiver.cpp)
target_link_libraries(host_receiver ${OpenCV_LIBS})

add_executable(onnx_test onnx_test.cpp)
target_include_directories(onnx_test PRIVATE ${ONNXRUNTIME_ROOT}/include)
target_link_directories(onnx_test PRIVATE ${ONNXRUNTIME_ROOT}/lib)
target_link_libraries(onnx_test onnxruntime ${OpenCV_LIBS})

add_executable(test1 test1.cpp)
target_link_libraries(test1 ${OpenCV_LIBS})

add_executable(pilot_app pilot_app.cpp)
target_include_directories(pilot_app PRIVATE ${ONNXRUNTIME_ROOT}/include)
target_link_directories(pilot_app PRIVATE ${ONNXRUNTIME_ROOT}/lib)
target_link_libraries(pilot_app MAVSDK::mavsdk onnxruntime ${OpenCV_LIBS} pthread)