cmake_minimum_required(VERSION 3.16)
project(NetworkProgrammingHomework LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

add_library(tcp_socket STATIC
    hw1_oop/src/tcp_socket.cpp
    hw1_oop/src/tcp_client.cpp
    hw1_oop/src/tcp_server.cpp
)
target_include_directories(tcp_socket PUBLIC hw1_oop/include)
if(WIN32)
    target_link_libraries(tcp_socket PUBLIC ws2_32)
endif()

add_executable(hw1_server hw1_oop/client_server/server.cpp)
target_link_libraries(hw1_server PRIVATE tcp_socket)
add_executable(hw1_client hw1_oop/client_server/client.cpp)
target_link_libraries(hw1_client PRIVATE tcp_socket)

add_executable(hw2_rps_server hw2_rps/rps_server.cpp)
target_link_libraries(hw2_rps_server PRIVATE tcp_socket)
add_executable(hw2_rps_client hw2_rps/rps_client.cpp)
target_link_libraries(hw2_rps_client PRIVATE tcp_socket)

add_executable(hw3_server hw3_support/server.cpp)
add_executable(hw3_client hw3_support/client.cpp)
if(WIN32)
    target_link_libraries(hw3_server PRIVATE ws2_32)
    target_link_libraries(hw3_client PRIVATE ws2_32)
endif()

add_executable(hw4_chat hw4_chat/complete/chat.cpp)
target_link_libraries(hw4_chat PRIVATE Threads::Threads)
if(WIN32)
    target_link_libraries(hw4_chat PRIVATE ws2_32)
endif()
