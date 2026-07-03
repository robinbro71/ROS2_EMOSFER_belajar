cmake_minimum_required(VERSION 3.8)
project(test)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

##################################### START ##########################################
# find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(mavros_msgs REQUIRED)

# Declare your node executable and link its source file
add_executable(test_node src/test_node.cpp)
ament_target_dependencies(test_node rclcpp std_msgs mavros_msgs)

add_executable(talker src/test_publisher.cpp)
ament_target_dependencies(talker rclcpp std_msgs)

add_executable(listener src/test_subscriber.cpp)
ament_target_dependencies(listener rclcpp std_msgs)
# Install the executable target so it can be picked up by 'ros2 run'
install(TARGETS
  test_node
  talker
  listener
  DESTINATION lib/${PROJECT_NAME}
)
install(DIRECTORY
  launch
  DESTINATION share/${PROJECT_NAME}/
)
###################################### END #########################################

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # the following line skips the linter which checks for copyrights
  # comment the line when a copyright and license is added to all source files
  set(ament_cmake_copyright_FOUND TRUE)
  # the following line skips cpplint (only works in a git repo)
  # comment the line when this package is in a git repo and when
  # a copyright and license is added to all source files
  set(ament_cmake_cpplint_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
