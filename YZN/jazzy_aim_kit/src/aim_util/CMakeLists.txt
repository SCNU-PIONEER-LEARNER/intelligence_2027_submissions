cmake_minimum_required(VERSION 3.8)
project(aim_util)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
endif()
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic -O3)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(eigen3_cmake_module REQUIRED)
find_package(Eigen3 REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(tf2_geometry_msgs REQUIRED)
find_package(OpenCV 4 REQUIRED)

add_library(${PROJECT_NAME} SHARED
  src/math_core.cpp
  src/pose_solver.cpp
  src/ekf_core.cpp
  src/err_state_kf.cpp
  src/table_compensator.cpp
  src/ballistics.cpp
  src/quat_bridge.cpp
  src/cam_project.cpp
  src/alive_pulse.cpp
)

target_include_directories(${PROJECT_NAME}
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
    ${OpenCV_INCLUDE_DIRS}
)

set(ros_dependencies rclcpp geometry_msgs sensor_msgs std_msgs tf2_geometry_msgs)
ament_target_dependencies(${PROJECT_NAME} ${ros_dependencies})
target_link_libraries(${PROJECT_NAME} Eigen3::Eigen ${OpenCV_LIBS})

install(DIRECTORY include/ DESTINATION include)
install(TARGETS ${PROJECT_NAME}
  EXPORT export_${PROJECT_NAME}
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib
  RUNTIME DESTINATION bin
  INCLUDES DESTINATION include
)

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_dependencies(${ros_dependencies} eigen3_cmake_module Eigen3 OpenCV)
ament_export_include_directories(include)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  find_package(ament_lint_auto REQUIRED)
  list(APPEND AMENT_LINT_AUTO_EXCLUDE ament_cmake_copyright ament_cmake_uncrustify ament_cmake_cpplint)
  ament_lint_auto_find_test_dependencies()
  foreach(_t test_math_core test_pose_solver test_debug_gate test_safe_queue test_worker_pool
             test_iekf_core test_cam_project test_img_ops test_rune_geom test_alive_pulse)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test/${_t}.cpp)
      ament_add_gtest(${_t} test/${_t}.cpp)
      target_link_libraries(${_t} ${PROJECT_NAME})
    endif()
  endforeach()
endif()

ament_package()
