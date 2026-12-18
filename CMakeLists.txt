cmake_minimum_required(VERSION 3.25)

# HELIX: Max for Live audio effect on Lemus's Lexicon Vortex emulation.
# Builds the helix~ external (.mxo on macOS, .mxe64 on Windows) into ./externals, or the engine tests
# (-DHELIX_TESTS=ON, any platform).

set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
option(HELIX_TESTS "Build the engine tests instead of the Max external" OFF)
file(STRINGS VERSION HELIX_VERSION)

set(VX "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lemus/vortex/core")
set(HELIX_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/engine/Engine.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/engine/Library.cpp"
	"${VX}/adsp2105.cpp" "${VX}/board.cpp" "${VX}/unit.cpp")
set(HELIX_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/engine" "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lemus")

if(HELIX_TESTS)
	project(HelixTests C CXX)
	set(CMAKE_CXX_STANDARD 17)
	set(CMAKE_CXX_STANDARD_REQUIRED ON)
	if(NOT CMAKE_BUILD_TYPE)
		set(CMAKE_BUILD_TYPE Release)
	endif()
	find_package(Threads REQUIRED)
	add_executable(engine_test tests/engine_test.cpp ${HELIX_SOURCES})
	target_include_directories(engine_test PRIVATE ${HELIX_INCLUDES})
	target_link_libraries(engine_test PRIVATE Threads::Threads)
	return()
endif()

set(C74_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/externals")
add_subdirectory(third_party/max-sdk-base)
project(Helix C CXX)
add_subdirectory(source/helix~)
