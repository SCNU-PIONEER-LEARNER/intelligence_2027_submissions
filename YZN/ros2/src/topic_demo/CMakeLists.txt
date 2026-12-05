# 设置cmake最低版本
cmake_minimum_required(VERSION 3.8)
# 项目名称
project(topic_demo)

# 设置C++标准
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# 查找依赖包
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

# ----------------发布者节点----------------
add_executable(publisher_node src/publisher.cpp)
# 链接依赖
ament_target_dependencies(publisher_node rclcpp std_msgs)

# ----------------订阅者节点----------------
add_executable(subscriber_node src/subscriber.cpp)
ament_target_dependencies(subscriber_node rclcpp std_msgs)

# 安装可执行文件到install目录
install(TARGETS
  publisher_node
  subscriber_node
  DESTINATION lib/${PROJECT_NAME}
)

# 测试相关
if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
