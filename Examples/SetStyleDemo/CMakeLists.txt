set(SETSTYLE_DEMO_SOURCES
    main.cpp
    demowindow.cpp
    demowindow.h
)

if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    qt_add_executable(SetStyleDemo
        MANUAL_FINALIZATION
        ${SETSTYLE_DEMO_SOURCES}
    )
else()
    add_executable(SetStyleDemo ${SETSTYLE_DEMO_SOURCES})
endif()

target_link_libraries(SetStyleDemo PRIVATE
    ExWidgets::ExWidgets
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
)

if(TARGET FluentUI3Style)
    target_link_libraries(SetStyleDemo PRIVATE FluentUI3Style)
endif()

if(NOT WIN32 AND TARGET FluentUI3Style)
    target_compile_definitions(SetStyleDemo PRIVATE HAS_FLUENTUI3_STYLE_LIB)
endif()

if(WIN32)
    set_target_properties(SetStyleDemo PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)
endif()

if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    qt_finalize_executable(SetStyleDemo)
endif()
