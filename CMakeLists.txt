cmake_minimum_required(VERSION 3.30.0)

if(NOT DEFINED ENV{VCPKG_ROOT})
    message(FATAL_ERROR "VCPKG_ROOT environment variable is not set. Please install vcpkg and set VCPKG_ROOT to the vcpkg root directory.")
endif()

set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")

project(cpp-setups VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


find_package(Boost REQUIRED COMPONENTS system filesystem thread log log_setup date_time)
add_executable(cpp-setups log_test.cpp)

target_include_directories(cpp-setups PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_include_directories(cpp-setups PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(cpp-setups PRIVATE ${Boost_LIBRARIES})