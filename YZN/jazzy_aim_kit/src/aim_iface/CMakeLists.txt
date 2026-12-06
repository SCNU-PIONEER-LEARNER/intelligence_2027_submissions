cmake_minimum_required(VERSION 3.8)
project(aim_iface)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rosidl_default_generators REQUIRED)
find_package(std_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/Plate.msg"
  "msg/PlateArray.msg"
  "msg/TrackTarget.msg"
  "msg/LightDebug.msg"
  "msg/LightDebugArray.msg"
  "msg/PlateDebug.msg"
  "msg/PlateDebugArray.msg"
  "msg/TrackStatus.msg"
  "msg/StampInfo.msg"
  "msg/ServoCmd.msg"
  DEPENDENCIES std_msgs geometry_msgs
)

ament_export_dependencies(rosidl_default_runtime)
ament_package()
