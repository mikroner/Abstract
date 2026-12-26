add_library(abstract-settings-widget STATIC settingswidget.cpp settingswidget.h percentedit.h)
set_target_properties(abstract-settings-widget PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(abstract-settings-widget PUBLIC Qt6::Widgets)
target_compile_definitions(abstract-settings-widget PRIVATE
    ABSTRACT_THEME_ROOT="${CMAKE_INSTALL_FULL_DATADIR}/plasma/desktoptheme"
    ABSTRACT_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/abstract-transparency")

add_executable(abstract-settings main.cpp)
target_link_libraries(abstract-settings PRIVATE abstract-settings-widget)

add_library(abstractstyleconfig MODULE styleconfigplugin.cpp)
target_link_libraries(abstractstyleconfig PRIVATE abstract-settings-widget)
set_target_properties(abstractstyleconfig PROPERTIES PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/kstyle_config")
install(TARGETS abstractstyleconfig LIBRARY DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/kstyle_config")

install(TARGETS abstract-settings RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS "${PROJECT_SOURCE_DIR}/scripts/abstract-transparency.py"
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR} RENAME abstract-transparency)
install(FILES abstract-settings.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(BUILD_TESTING)
    add_executable(abstract-config-smoke configsmoke.cpp)
    target_link_libraries(abstract-config-smoke PRIVATE Qt6::Widgets)
    add_dependencies(abstract-config-smoke abstractstyleconfig)
    add_test(NAME abstract-config-smoke COMMAND abstract-config-smoke "${CMAKE_BINARY_DIR}/plugins")
    set_tests_properties(abstract-config-smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS DBus)
add_executable(abstract-profile-sync profilesync.cpp)
target_link_libraries(abstract-profile-sync PRIVATE Qt6::Core Qt6::DBus)
target_compile_definitions(abstract-profile-sync PRIVATE
    ABSTRACT_THEME_ROOT="${CMAKE_INSTALL_FULL_DATADIR}/plasma/desktoptheme"
    ABSTRACT_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/abstract-transparency")
install(TARGETS abstract-profile-sync RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Use an absolute XDG autostart destination. KDEInstallDirs can set a
# prefix-relative SYSCONFDIR, which would place this desktop file under
# /usr/etc rather than the RPM-owned /etc/xdg/autostart directory.
set(ABSTRACT_AUTOSTART_DIR "${CMAKE_INSTALL_FULL_SYSCONFDIR}/xdg/autostart"
    CACHE PATH "XDG autostart directory for the profile synchronization helper")
install(FILES abstract-profile-sync.desktop DESTINATION "${ABSTRACT_AUTOSTART_DIR}")

if(BUILD_TESTING)
    add_executable(abstract-profile-smoke profilesmoke.cpp)
    target_link_libraries(abstract-profile-smoke PRIVATE Qt6::Core)
    add_test(NAME abstract-profile-smoke COMMAND abstract-profile-smoke)
endif()
