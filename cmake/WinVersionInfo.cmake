# 为 Windows 动态库生成并嵌入版本资源（.rc）

set(_FLUENT_RC_TEMPLATE "${CMAKE_CURRENT_LIST_DIR}/versioninfo.rc.in")

function(fluent_add_win32_version_info target description)
    if(NOT WIN32)
        return()
    endif()

    set(RC_MAJOR "${PROJECT_VERSION_MAJOR}")
    set(RC_MINOR "${PROJECT_VERSION_MINOR}")
    set(RC_PATCH "${PROJECT_VERSION_PATCH}")
    if("${RC_MAJOR}" STREQUAL "")
        set(RC_MAJOR 0)
    endif()
    if("${RC_MINOR}" STREQUAL "")
        set(RC_MINOR 0)
    endif()
    if("${RC_PATCH}" STREQUAL "")
        set(RC_PATCH 0)
    endif()

    set(RC_TARGET "${target}")
    get_target_property(RC_DEBUG_POSTFIX ${target} DEBUG_POSTFIX)
    if(NOT RC_DEBUG_POSTFIX)
        set(RC_DEBUG_POSTFIX "")
    endif()
    set(RC_DESCRIPTION "${description} (Qt ${QT_VERSION})")
    set(RC_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target}_version.rc")

    configure_file("${_FLUENT_RC_TEMPLATE}" "${RC_FILE}" @ONLY)
    target_sources(${target} PRIVATE "${RC_FILE}")
endfunction()
