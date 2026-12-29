cmake_minimum_required(VERSION 3.21)

project(AkieGUI LANGUAGES C)

option(AKIEGUI_BUILD_LIB "Build AkieGUI static library" ON)
option(AKIEGUI_BUILD_WIN32_DEMO "Build Win32 GDI demo" OFF)
option(AKIEGUI_BUILD_TESTS "Build host regression tests (CTest)" OFF)

set(AKIEGUI_PORT_INCLUDE_DIR "" CACHE PATH "Directory containing a platform-specific akiegui_port.h")

set(AKIEGUI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/AkieGUISources.cmake")

if(AKIEGUI_BUILD_LIB)
add_library(AkieGUI STATIC ${AKIEGUI_LIB_SOURCES})

add_library(AkieGUI::AkieGUI ALIAS AkieGUI)

if(AKIEGUI_PORT_INCLUDE_DIR)
	target_include_directories(AkieGUI BEFORE PUBLIC
		"${AKIEGUI_PORT_INCLUDE_DIR}"
	)
endif()

target_include_directories(AkieGUI PUBLIC ${AKIEGUI_INCLUDE_DIRS})

target_compile_features(AkieGUI PUBLIC c_std_11)
endif()

if(AKIEGUI_BUILD_WIN32_DEMO AND WIN32)
	add_subdirectory(platform/win32)
endif()

if(AKIEGUI_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()
