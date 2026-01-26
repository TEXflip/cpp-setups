cmake_minimum_required(VERSION 3.30.0)

if(NOT DEFINED ENV{VCPKG_ROOT})
    message(FATAL_ERROR "VCPKG_ROOT environment variable is not set. Please install vcpkg and set VCPKG_ROOT to the vcpkg root directory.")
endif()

set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


# Boost.Log setup
project(boost-log VERSION 0.1.0 LANGUAGES C CXX)

find_package(Boost REQUIRED COMPONENTS system filesystem thread log log_setup date_time)
add_executable(boost-log log_test.cpp)

target_include_directories(boost-log PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_include_directories(boost-log PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(boost-log PRIVATE ${Boost_LIBRARIES})

# Boost Beast Http server
project(boost-beast-http VERSION 0.1.0 LANGUAGES C CXX)
find_package(Boost REQUIRED COMPONENTS beast)
add_executable(boost-beast-http http_server.cpp)
target_include_directories(boost-beast-http PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(boost-beast-http PRIVATE ${Boost_LIBRARIES})


# FTXUI setup
project(ftxui-setup VERSION 0.1.0 LANGUAGES C CXX)
find_package(ftxui REQUIRED)
add_executable(ftxui-setup ftxui.cpp)
target_link_libraries(ftxui-setup PRIVATE ftxui::screen ftxui::component)

# config setup
project(config-setup VERSION 0.1.0 LANGUAGES C CXX)
find_package(Boost REQUIRED COMPONENTS json)
add_executable(config-setup src/config/config.cpp)
target_include_directories(config-setup PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(config-setup PRIVATE ${Boost_LIBRARIES})