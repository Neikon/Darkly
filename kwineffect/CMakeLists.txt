kcoreaddons_add_plugin(dmtFloatingTitlebar
    SOURCES floatingTitlebar.cpp
    INSTALL_NAMESPACE "kwin/effects/plugins"
)
target_link_libraries(dmtFloatingTitlebar
    PRIVATE
        KWin::kwin
        KDecoration3::KDecoration
)
