cmake_minimum_required(VERSION 3.10)
project(link_driver)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_definitions(-Wall -Werror)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ament_cmake_auto REQUIRED)
ament_auto_find_build_dependencies()

ament_auto_add_library(${PROJECT_NAME} SHARED
  src/link_node.cpp
  src/frame_crc.cpp
)

rclcpp_components_register_node(${PROJECT_NAME}
  PLUGIN link_driver::LinkNode
  EXECUTABLE link_driver_node
)

ament_auto_package(
  INSTALL_TO_SHARE
  config
  launch
)
