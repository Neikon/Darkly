find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Qml)

add_executable(dmt-material-colors main.cpp
    ../../kstyle/config/plasmapanelopacity.cpp
    ../../kstyle/config/gtkpalette.cpp
)
target_link_libraries(dmt-material-colors PRIVATE Qt6::Core Qt6::Gui Qt6::DBus Qt6::Qml KF6::ConfigCore)
qt6_add_resources(dmt-material-colors "material_palette" PREFIX "/dmt" FILES material-color-utilities.js)
qt6_add_resources(dmt-material-colors "dmt_gtk_palette"
    PREFIX "/dmt/gtk"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../../kstyle/config/gtk"
    FILES ../../kstyle/config/gtk/common.css ../../kstyle/config/gtk/gtk4.css
)
install(TARGETS dmt-material-colors DESTINATION ${KDE_INSTALL_BINDIR})
install(FILES dmt-material-colors.desktop DESTINATION ${KDE_INSTALL_AUTOSTARTDIR})
install(FILES LICENSE DESTINATION ${KDE_INSTALL_DATADIR}/licenses/dmt RENAME material-color-utilities.LICENSE)

if(BUILD_TESTING)
    enable_testing()
    target_compile_definitions(dmt-material-colors PRIVATE DMT_PALETTE_SELF_TEST)
    add_test(NAME dmt-material-palette COMMAND dmt-material-colors --self-test)
endif()
