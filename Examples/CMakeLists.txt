# Qt 6 still builds AudiomaticMini for its own executable. Gallery's music page
# compiles pages/media/localplayer and does not link AudiomaticMiniWidgets.
# Qt 5 skips the examples that require Qt 6 Multimedia.
if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS Multimedia Network)
if(NOT ANDROID)
    add_subdirectory(AudiomaticMini)
endif()
else()
    message(STATUS "AudiomaticMini and SpectrumDemo skipped: Qt 6 is required.")
endif()

add_subdirectory(Gallery)
add_subdirectory(SetStyleDemo)
if(NOT ANDROID)
    add_subdirectory(Win11Clock)
    add_subdirectory(TerminalDemo)
endif()

if(ANDROID AND QT_VERSION_MAJOR GREATER_EQUAL 6)
    add_subdirectory(AndroidGallery)
endif()
