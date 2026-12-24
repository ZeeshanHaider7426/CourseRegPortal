cmake_minimum_required(VERSION 3.10)
project(CourseRegPortal LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt5 COMPONENTS Widgets REQUIRED)
add_executable(course_portal app/main.cpp app/common/data.cpp)
target_include_directories(course_portal PRIVATE
    app app/common module1-249584 module2-249625 extra-feature)
target_link_libraries(course_portal PRIVATE Qt5::Widgets)
