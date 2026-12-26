install(FILES DMTDark.colors DMTLight.colors
        DESTINATION ${KDE_INSTALL_DATADIR}/color-schemes)

foreach(variant IN ITEMS Dark Light)
    set(base "${CMAKE_CURRENT_SOURCE_DIR}/DMT${variant}.colors")
    set(pastel "${CMAKE_CURRENT_BINARY_DIR}/DMT${variant}Pastel.colors")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${base}")
    file(READ "${base}" scheme)
    # Plasma updates tinted roles whenever it applies a new wallpaper accent.
    string(REPLACE "[General]\nColorScheme=DMT${variant}\nName=DMT ${variant}"
                   "[General]\nColorScheme=DMT${variant}Pastel\nName=DMT ${variant} Pastel\nTintFactor=0.38"
                   scheme "${scheme}")
    file(GENERATE OUTPUT "${pastel}" CONTENT "${scheme}")
    install(FILES "${pastel}" DESTINATION ${KDE_INSTALL_DATADIR}/color-schemes)
endforeach()
