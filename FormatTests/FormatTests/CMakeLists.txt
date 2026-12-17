# CMakeList.txt : CMake project for FormatTests, include source and define
# project specific logic here.
#

# Add source to this project's executable.
add_executable (FormatTests 
    "FormatTests.cpp" 
    "FormatTests.h"
    "StringFormat.cpp"
    "StringFormat.h")

if(WIN32)
	FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.14.0
    )
    FetchContent_MakeAvailable(Catch2)
elseif(UNIX)
    find_package(Catch2 3 REQUIRED)
endif()

set_property(TARGET FormatTests PROPERTY CXX_STANDARD 23)

target_link_libraries(FormatTests PRIVATE Catch2::Catch2WithMain)

include(CTest)
include(Catch)

catch_discover_tests(FormatTests
    PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

# TODO: Add tests and install targets if needed.
