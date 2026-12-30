if(APPLE)
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        set(KELLOGG_OSX_DEPLOYMENT_TARGET "${CMAKE_OSX_DEPLOYMENT_TARGET}")
    else()
        set(KELLOGG_OSX_DEPLOYMENT_TARGET "14.0")
    endif()

    set(_kellogg_info_plist "${CMAKE_CURRENT_BINARY_DIR}/packaging/Info.plist")
    configure_file(
        "${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in"
        "${_kellogg_info_plist}"
        @ONLY
    )

    install(TARGETS kellogg_app
        RUNTIME DESTINATION "Kellogg.app/Contents/MacOS"
    )
    install(FILES "${_kellogg_info_plist}"
        DESTINATION "Kellogg.app/Contents"
    )
    install(FILES
        "${PROJECT_SOURCE_DIR}/packaging/macos/Kellogg.icns"
        "${PROJECT_SOURCE_DIR}/LICENSE"
        "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        DESTINATION "Kellogg.app/Contents/Resources"
    )
    install(CODE "
        execute_process(
            COMMAND codesign --force --deep --sign - \"\${CMAKE_INSTALL_PREFIX}/Kellogg.app\"
            COMMAND_ERROR_IS_FATAL ANY
        )
    ")

    set(CPACK_GENERATOR "DragNDrop")
    set(CPACK_PACKAGE_ICON "${PROJECT_SOURCE_DIR}/packaging/macos/Kellogg.icns")
    set(CPACK_DMG_VOLUME_NAME "Kellogg's Land")
    set(CPACK_DMG_BACKGROUND_IMAGE "${PROJECT_SOURCE_DIR}/packaging/macos/dmg-background.tiff")
    set(CPACK_DMG_DS_STORE "${PROJECT_SOURCE_DIR}/packaging/macos/DS_Store")
    set(CPACK_DMG_FORMAT "UDZO")
    set(CPACK_PACKAGE_FILE_NAME "Kellogg-macOS-${CMAKE_SYSTEM_PROCESSOR}")
elseif(WIN32)
    install(TARGETS kellogg_app
        RUNTIME DESTINATION "."
    )
    install(FILES
        "${PROJECT_SOURCE_DIR}/packaging/windows/README.txt"
        "${PROJECT_SOURCE_DIR}/LICENSE"
        "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        DESTINATION "."
    )

    set(_kellogg_win_arch "${CMAKE_SYSTEM_PROCESSOR}")
    if(_kellogg_win_arch STREQUAL "AMD64" OR _kellogg_win_arch STREQUAL "x86_64")
        set(_kellogg_win_arch "x64")
    endif()

    set(CPACK_GENERATOR "ZIP")
    set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
    set(CPACK_PACKAGE_FILE_NAME "Kellogg-Windows-${_kellogg_win_arch}")
else()
    install(TARGETS kellogg_app RUNTIME DESTINATION "bin")
    install(FILES
        "${PROJECT_SOURCE_DIR}/LICENSE"
        "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        DESTINATION "share/doc/kellogg"
    )
    set(CPACK_GENERATOR "TGZ")
    set(CPACK_PACKAGE_FILE_NAME "Kellogg-Linux-${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(CPACK_PACKAGE_NAME "Kellogg")
set(CPACK_PACKAGE_VENDOR "gegenschall")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
include(CPack)
