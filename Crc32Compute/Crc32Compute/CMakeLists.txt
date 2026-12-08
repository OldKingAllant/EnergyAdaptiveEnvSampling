# CMakeList.txt : CMake project for Crc32Compute, include source and define
# project specific logic here.
#

# Add source to this project's executable.
add_executable (Crc32Compute "Crc32Compute.cpp" "Crc32Compute.h")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET Crc32Compute PROPERTY CXX_STANDARD 23)
endif()

add_custom_command(
	TARGET Crc32Compute POST_BUILD
	COMMAND cp ${CMAKE_CURRENT_BINARY_DIR}/Crc32Compute.exe ${CMAKE_SOURCE_DIR}
	VERBATIM
)

# TODO: Add tests and install targets if needed.
