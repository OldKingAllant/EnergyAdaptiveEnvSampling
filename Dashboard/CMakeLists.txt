cmake_minimum_required(VERSION 4.2)

project(EnvSensingDashboard C CXX)

set(CMAKE_CXX_STANDARD 23)

include(${CMAKE_SOURCE_DIR}/deps.cmake)

add_subdirectory(${CMAKE_SOURCE_DIR}/ImGui)
add_subdirectory(${CMAKE_SOURCE_DIR}/ImPlot)
add_subdirectory(${CMAKE_SOURCE_DIR}/Backend)
add_subdirectory(${CMAKE_SOURCE_DIR}/Frontend)