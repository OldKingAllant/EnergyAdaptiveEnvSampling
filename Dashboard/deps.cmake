include(FetchContent)

set(FETCHCONTENT_UPDATES_DISCONNECTED ON)

if(WIN32)
    FetchContent_Declare(
        SimpleBLE
        GIT_REPOSITORY https://github.com/simpleble/simpleble.git
        GIT_TAG v1.5.1
    )
    FetchContent_MakeAvailable(SimpleBLE)
    add_subdirectory(${simpleble_SOURCE_DIR}/simpleble ${CMAKE_BINARY_DIR}/simpleble)
    ######################################
    FetchContent_Declare(
        imgui 
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG b8287e786bd5003f5c9f6e41949a2bf9f66ed819
    )
    FetchContent_MakeAvailable(imgui)
    set(imgui_src_dir ${imgui_SOURCE_DIR})
    ######################################
    FetchContent_Declare(
        sdl3 
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.4.22
    )
    FetchContent_MakeAvailable(sdl3)
    ######################################
    FetchContent_Declare(
        magic_enum
        GIT_REPOSITORY https://github.com/Neargye/magic_enum.git
        GIT_TAG v0.10.0
    )
    FetchContent_MakeAvailable(magic_enum)
    ######################################
    FetchContent_Declare(
        glad
        GIT_REPOSITORY https://github.com/Dav1dde/glad
        GIT_TAG        v2.0.8
        GIT_SHALLOW    TRUE
        GIT_PROGRESS   TRUE
    )

    FetchContent_MakeAvailable(glad)
    
    add_subdirectory("${glad_SOURCE_DIR}/cmake" glad_cmake)
    glad_add_library(glad STATIC REPRODUCIBLE EXCLUDE_FROM_ALL LOADER API gl:core=4.6)
    ######################################
    FetchContent_Declare(
        implot 
        GIT_REPOSITORY https://github.com/epezent/implot.git
        GIT_TAG v1.1
    )
    FetchContent_MakeAvailable(implot)
    set(implot_src_dir ${implot_SOURCE_DIR})
endif()