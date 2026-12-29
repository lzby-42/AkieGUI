# Single source of truth for AkieGUI library sources and include directories.
# Expects AKIEGUI_ROOT to be set by the caller (defaults to parent of cmake/).
if(NOT DEFINED AKIEGUI_ROOT)
    get_filename_component(AKIEGUI_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

set(AKIEGUI_LIB_SOURCES
    "${AKIEGUI_ROOT}/Core/Src/akiegui_core.c"
    "${AKIEGUI_ROOT}/Core/Src/akiegui_memory.c"
    "${AKIEGUI_ROOT}/Common/Src/akiegui_error.c"
    "${AKIEGUI_ROOT}/Common/Src/akiegui_draw.c"
    "${AKIEGUI_ROOT}/Common/Src/akiegui_touch.c"
    "${AKIEGUI_ROOT}/Widget/akiegui_widget.c"
    "${AKIEGUI_ROOT}/Widget/Button/akiegui_button.c"
    "${AKIEGUI_ROOT}/Widget/Image/akiegui_image.c"
    "${AKIEGUI_ROOT}/Widget/Label/akiegui_label.c"
    "${AKIEGUI_ROOT}/Widget/Progress/akiegui_progress.c"
    "${AKIEGUI_ROOT}/Fonts/akiegui_font_ascii.c"
    "${AKIEGUI_ROOT}/Fonts/akiegui_font_chinese.c"
)

set(AKIEGUI_INCLUDE_DIRS
    "${AKIEGUI_ROOT}"
    "${AKIEGUI_ROOT}/Core/Inc"
    "${AKIEGUI_ROOT}/Common/Inc"
    "${AKIEGUI_ROOT}/Widget"
    "${AKIEGUI_ROOT}/Widget/Button"
    "${AKIEGUI_ROOT}/Widget/Image"
    "${AKIEGUI_ROOT}/Widget/Label"
    "${AKIEGUI_ROOT}/Widget/Progress"
    "${AKIEGUI_ROOT}/Fonts"
)
