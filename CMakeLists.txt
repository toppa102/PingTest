cmake_minimum_required(VERSION 3.8)

project("PingTest")

find_package(raylib CONFIG REQUIRED)

add_executable(PingTest "src/Client.cpp")
add_executable(PingTestServer "src/Server.cpp")

if (CMAKE_VERSION VERSION_GREATER 3.12)
    set_property(TARGET PingTest PROPERTY CXX_STANDARD 20)
    set_property(TARGET PingTestServer PROPERTY CXX_STANDARD 20)
endif()

target_link_libraries(PingTest PRIVATE raylib)
