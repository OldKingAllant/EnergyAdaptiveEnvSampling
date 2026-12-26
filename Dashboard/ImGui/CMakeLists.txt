set(ImGuiSrc
    ${imgui_src_dir}/imgui.cpp
    ${imgui_src_dir}/imgui_widgets.cpp
    ${imgui_src_dir}/imgui_draw.cpp
    ${imgui_src_dir}/imgui_tables.cpp
    ${imgui_src_dir}/backends/imgui_impl_opengl3.cpp
    ${imgui_src_dir}/backends/imgui_impl_sdl3.cpp
    ${imgui_src_dir}/misc/cpp/imgui_stdlib.cpp
)

add_library(ImGui STATIC ${ImGuiSrc})

target_include_directories(ImGui PRIVATE ${imgui_src_dir})
target_include_directories(ImGui PRIVATE ${sdl3_SOURCE_DIR}/include)