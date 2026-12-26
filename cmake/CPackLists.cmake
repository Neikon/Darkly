set(DMT_PACKAGE_RELEASE "1" CACHE STRING "Distribution package revision")
set(CPACK_PACKAGE_NAME "dmt")
set(CPACK_PACKAGE_VENDOR "DMT")
set(CPACK_PACKAGE_CONTACT "Neikon <1765319+Neikon@users.noreply.github.com>")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/Neikon/Darkly/tree/DMT")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Darkly Material Tokamak theme for KDE Plasma 6")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/COPYING")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_STRIP_FILES TRUE)
set(CPACK_VERBATIM_VARIABLES TRUE)

if(BUILD_RPMS)
    set(CPACK_GENERATOR RPM)
    set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
    set(CPACK_RPM_PACKAGE_RELEASE "${DMT_PACKAGE_RELEASE}")
    set(CPACK_RPM_PACKAGE_LICENSE "GPL-2.0-or-later")
    install(FILES COPYING DESTINATION share/licenses/dmt)
    set(CPACK_RPM_USER_FILELIST "%license /usr/share/licenses/dmt/COPYING")
    set(CPACK_RPM_PACKAGE_REQUIRES "plasma-workspace")
    set(CPACK_RPM_PACKAGE_RECOMMENDS "kde-gtk-config")
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        /usr/bin /usr/lib64/qt6 /usr/lib64/qt6/plugins
        /usr/lib64/qt6/plugins/styles /usr/lib64/qt6/plugins/kstyle_config
        /usr/lib64/qt6/plugins/org.kde.kdecoration3 /usr/lib64/qt6/plugins/org.kde.kdecoration3.kcm
        /usr/share/applications /usr/share/color-schemes /usr/share/icons /usr/share/icons/hicolor
        /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps /usr/share/licenses
        /usr/share/kstyle /usr/share/kstyle/themes /usr/share/kwin /usr/share/kwin/effects
        /usr/share/plasma /usr/share/plasma/desktoptheme /usr/share/plasma/look-and-feel)
else()
    set(CPACK_GENERATOR DEB)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_RELEASE "${DMT_PACKAGE_RELEASE}")
    set(CPACK_DEBIAN_PACKAGE_SECTION "kde")
    install(FILES COPYING DESTINATION share/doc/dmt RENAME copyright)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "plasma-workspace")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "kde-config-gtk-style")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS TRUE)
endif()

include(CPack)
