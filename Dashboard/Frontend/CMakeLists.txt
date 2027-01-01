set(DashboardFrontendSrc
    ${CMAKE_CURRENT_SOURCE_DIR}/dashboard_frontend.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dashboard_window.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dashboard_window.cpp
)

add_executable(DashboardFrontend ${DashboardFrontendSrc})

#find_package(SimpleBLE REQUIRED CONFIG)

target_link_directories(DashboardFrontend PRIVATE ${CMAKE_BINARY_DIR}/Backend)
target_link_libraries(DashboardFrontend PRIVATE DashboardBackend)
target_link_libraries(DashboardFrontend PRIVATE simpleble::simpleble)
target_link_libraries(DashboardFrontend PRIVATE ImGui)
target_link_libraries(DashboardFrontend PRIVATE SDL3::SDL3-shared)
target_link_libraries(DashboardFrontend PRIVATE glad)
target_link_libraries(DashboardFrontend PRIVATE ImPlot)

target_include_directories(DashboardFrontend PRIVATE ${CMAKE_SOURCE_DIR}/Backend)
target_include_directories(DashboardFrontend PRIVATE ${imgui_SOURCE_DIR})
target_include_directories(DashboardFrontend PRIVATE ${implot_SOURCE_DIR})

if(WIN32)
    add_custom_command(TARGET DashboardFrontend POST_BUILD 
        COMMAND ${CMAKE_COMMAND} -E copy ${sdl3_BINARY_DIR}/SDL3.dll ${CMAKE_CURRENT_BINARY_DIR})
endif()