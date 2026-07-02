cmake_minimum_required(VERSION 3.10)
project(QtDisplay)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets)
find_package(OpenCV REQUIRED)
find_package(nlohmann_json REQUIRED)

# 共享内存库路径
include_directories(/home/tony/ShareMemoryRingBuffer1/include)
link_directories(/home/tony/ShareMemoryRingBuffer1/build)

add_executable(qt_display
    main.cpp
    mainwindow.h
    mainwindow.cpp
)

target_link_libraries(qt_display
    Qt5::Widgets
    ${OpenCV_LIBS}
    SimpleShm SharedMemoryRingBuffer pthread rt
    nlohmann_json::nlohmann_json
)
