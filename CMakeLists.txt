cmake_minimum_required(VERSION 3.10)
project(IntegratedDemo)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 先找到 OpenCV
find_package(OpenCV REQUIRED)

# 共享内存库路径
set(SHM_INCLUDE_DIR /home/tony/ShareMemoryRingBuffer1/include)
set(SHM_LIB_DIR /home/tony/ShareMemoryRingBuffer1/build)
include_directories(${SHM_INCLUDE_DIR})
include_directories(${OpenCV_INCLUDE_DIRS})
link_directories(${SHM_LIB_DIR})

# ---- 摄像头发布者 ----
add_executable(camera_publisher camera_publisher.cpp)
target_link_libraries(camera_publisher
    SimpleShm SharedMemoryRingBuffer pthread rt
    ${OpenCV_LIBS}
)

# ---- 推理节点 ----
add_executable(yolo_inference yolo_inference.cpp)
target_link_libraries(yolo_inference
    SimpleShm SharedMemoryRingBuffer pthread rt
    ${OpenCV_LIBS}
    /usr/local/lib/libonnxruntime.so
)

# ---- Qt 子项目 ----
add_subdirectory(qt_display)
