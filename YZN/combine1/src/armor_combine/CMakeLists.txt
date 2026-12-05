cmake_minimum_required(VERSION 3.8)
project(armor_combine)

# 手动指定系统OpenCV4路径（ubuntu noble libopencv-dev）
set(OpenCV_DIR "/usr/lib/cmake/opencv4")

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(OpenCV REQUIRED)

add_executable(video_publisher src/video_publisher.cpp)
ament_target_dependencies(video_publisher
  rclcpp
  sensor_msgs
  cv_bridge
  OpenCV
)

add_executable(armor_subscriber src/armor_subscriber.cpp)
ament_target_dependencies(armor_subscriber
  rclcpp
  sensor_msgs
  cv_bridge
  OpenCV
)

install(TARGETS
  video_publisher
  armor_subscriber
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
