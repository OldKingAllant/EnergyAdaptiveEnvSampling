set(DashboardBackendSrc
    ${CMAKE_CURRENT_SOURCE_DIR}/dashboard_backend.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dashboard_backend.hpp
)

add_library(DashboardBackend STATIC ${DashboardBackendSrc})

target_link_libraries(DashboardBackend PRIVATE simpleble::simpleble)
target_link_libraries(DashboardBackend PRIVATE magic_enum::magic_enum)

target_include_directories(DashboardBackend PRIVATE ${simpleble_SOURCE_DIR}/simpleble/include)
target_include_directories(DashboardBackend PRIVATE ${CMAKE_BINARY_DIR}/simpleble/export)