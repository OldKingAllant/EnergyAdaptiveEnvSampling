set(ImPlotSrc 
	${implot_src_dir}/implot.cpp 
	${implot_src_dir}/implot_items.cpp
)

add_library(ImPlot STATIC ${ImPlotSrc})

target_include_directories(ImPlot PRIVATE ${imgui_src_dir})
target_include_directories(ImPlot PRIVATE ${implot_src_dir})