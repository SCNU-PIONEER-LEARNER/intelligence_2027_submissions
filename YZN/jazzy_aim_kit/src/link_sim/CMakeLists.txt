cmake_minimum_required(VERSION 3.8)
project(link_sim)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

add_executable(link_sim_node
  src/sim_node.cpp
  src/frame_crc.cpp
)
target_include_directories(link_sim_node PRIVATE include)
ament_target_dependencies(link_sim_node rclcpp std_msgs)

install(TARGETS link_sim_node DESTINATION lib/${PROJECT_NAME})

ament_package()
