cmake_minimum_required(VERSION 3.16)

project(TerminalDemo VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(MSVC)
    add_compile_options(/wd4273 /utf-8)
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Gui Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Widgets)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    get_filename_component(WINDOW11STYLE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
    if(NOT TARGET ExWidgets::ExWidgets)
        add_subdirectory("${WINDOW11STYLE_ROOT}/ExWidgets"
                         "${CMAKE_CURRENT_BINARY_DIR}/dependencies/ExWidgets")
    endif()
    if(NOT TARGET Frameless::Frameless)
        add_subdirectory("${WINDOW11STYLE_ROOT}/frameless"
                         "${CMAKE_CURRENT_BINARY_DIR}/dependencies/frameless")
    endif()
endif()

set(TERMINAL_DEMO_SOURCES
    main.cpp
    terminaltitlebar.h
    terminaltitlebar.cpp
    terminalwindow.h
    terminalwindow.cpp
)

if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    qt_add_executable(TerminalDemo MANUAL_FINALIZATION ${TERMINAL_DEMO_SOURCES})
else()
    add_executable(TerminalDemo ${TERMINAL_DEMO_SOURCES})
endif()

target_link_libraries(TerminalDemo PRIVATE
    ExWidgets::ExWidgets
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
)

if(NOT WIN32 AND TARGET FluentUI3Style)
    target_link_libraries(TerminalDemo PRIVATE FluentUI3Style)
    target_compile_definitions(TerminalDemo PRIVATE HAS_FLUENTUI3_STYLE_LIB)
endif()

if(TARGET Frameless::Frameless)
    target_compile_definitions(TerminalDemo PRIVATE TERMINALDEMO_ENABLE_FRAMELESS)
    target_link_libraries(TerminalDemo PRIVATE Frameless::Frameless)
endif()

set_target_properties(TerminalDemo PROPERTIES
    WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
    DEBUG_POSTFIX d
)

if(NOT WIN32)
    set_target_properties(TerminalDemo PROPERTIES
        BUILD_RPATH "$ORIGIN/../lib"
        INSTALL_RPATH "$ORIGIN/../lib"
    )
endif()

if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    qt_finalize_executable(TerminalDemo)
endif()
