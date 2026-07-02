cmake_minimum_required(VERSION 3.5)
project(ros_bridge)

# 找 ROS2 依赖
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(std_msgs REQUIRED)

# 找 OpenCV 和共享内存库
find_package(OpenCV REQUIRED)
set(SHM_INCLUDE_DIR /home/tony/ShareMemoryRingBuffer1/include)
set(SHM_LIB_DIR /home/tony/ShareMemoryRingBuffer1/build)
include_directories(${SHM_INCLUDE_DIR} ${OpenCV_INCLUDE_DIRS})
link_directories(${SHM_LIB_DIR})

# ---- image_to_shm 节点 ----
add_executable(image_to_shm src/image_to_shm.cpp)
target_link_libraries(image_to_shm
  rclcpp::rclcpp
  ${OpenCV_LIBS}
  SimpleShm SharedMemoryRingBuffer pthread rt
  ${cv_bridge_LIBRARIES}
)

# ---- detections_to_ros 节点 ----
add_executable(detections_to_ros src/detections_to_ros.cpp)
target_link_libraries(detections_to_ros
  rclcpp::rclcpp
  std_msgs
  SimpleShm SharedMemoryRingBuffer pthread rt
)

# 安装
install(TARGETS image_to_shm detections_to_ros
  DESTINATION lib/${PROJECT_NAME})

ament_package()
