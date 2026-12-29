cmake_minimum_required(VERSION 3.21)

project(AkieGUI LANGUAGES C)

option(AKIEGUI_BUILD_LIB "Build AkieGUI static library" ON)
option(AKIEGUI_BUILD_WIN32_DEMO "Build Win32 GDI demo" OFF)
option(AKIEGUI_BUILD_TESTS "Build host regression tests (CTest)" OFF)

set(AKIEGUI_PORT_INCLUDE_DIR "" CACHE PATH "Directory containing a platform-specific akiegui_port.h")

if(AKIEGUI_BUILD_LIB)
add_library(AkieGUI STATIC
	Core/Src/akiegui_core.c
	Core/Src/akiegui_memory.c
	Common/Src/akiegui_error.c
	Common/Src/akiegui_draw.c
	Common/Src/akiegui_touch.c
	Widget/akiegui_widget.c
	Widget/Button/akiegui_button.c
	Widget/Image/akiegui_image.c
	Widget/Label/akiegui_label.c
	Widget/Progress/akiegui_progress.c
	Fonts/akiegui_font_ascii.c
	Fonts/akiegui_font_chinese.c
)

add_library(AkieGUI::AkieGUI ALIAS AkieGUI)

if(AKIEGUI_PORT_INCLUDE_DIR)
	target_include_directories(AkieGUI BEFORE PUBLIC
		"${AKIEGUI_PORT_INCLUDE_DIR}"
	)
endif()

target_include_directories(AkieGUI PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc"
	"${CMAKE_CURRENT_SOURCE_DIR}/Common/Inc"
	"${CMAKE_CURRENT_SOURCE_DIR}/Widget"
	"${CMAKE_CURRENT_SOURCE_DIR}/Widget/Button"
	"${CMAKE_CURRENT_SOURCE_DIR}/Widget/Image"
	"${CMAKE_CURRENT_SOURCE_DIR}/Widget/Label"
	"${CMAKE_CURRENT_SOURCE_DIR}/Widget/Progress"
	"${CMAKE_CURRENT_SOURCE_DIR}/Fonts"
)

target_compile_features(AkieGUI PUBLIC c_std_11)
endif()

if(AKIEGUI_BUILD_WIN32_DEMO AND WIN32)
	add_subdirectory(platform/win32)
endif()

if(AKIEGUI_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()
