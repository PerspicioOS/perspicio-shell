cmake_minimum_required(VERSION 3.21)
project(PerspicioShell VERSION 0.2.0 LANGUAGES CXX
        DESCRIPTION "Graphical shell for Perspicio OS")

set(SHELL_PACKAGE_VERSION "${PROJECT_VERSION}~teste5+ui3")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(PERSPICIO_SHELL_BUILD_TESTS "Compilar os testes automáticos" ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui DBus Qml Quick QuickControls2)
foreach(framework Config GlobalAccel KIO NetworkManagerQt Service WindowSystem)
    find_package(KF6${framework} 6.6 REQUIRED)
endforeach()
find_package(KF6PulseAudioQt 1.4 REQUIRED)
find_package(KWayland 6.3 REQUIRED)
include(GNUInstallDirs)
qt_standard_project_setup(REQUIRES 6.8)

# ---------- Módulo QML interno, com a lógica em C++ ----------
qt_add_library(shellui STATIC)
set_source_files_properties(qml/Panels.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(SHELL_QML
    qml/Main.qml qml/Panels.qml qml/PanelLoader.qml
    qml/Backdrop.qml qml/TopBar.qml qml/Dock.qml qml/DockWindow.qml qml/Launcher.qml qml/NotificationPopups.qml qml/OnScreenDisplay.qml
    qml/panels/PanelWindow.qml qml/panels/NetworkPanel.qml qml/panels/SoundPanel.qml qml/panels/BrightnessPanel.qml
    qml/panels/PowerPanel.qml qml/panels/CalendarPanel.qml qml/panels/NotificationsPanel.qml
    qml/controls/AppIcon.qml qml/controls/BarButton.qml qml/controls/DockItem.qml qml/controls/Glyph.qml
    qml/controls/IconButton.qml qml/controls/LevelRow.qml qml/controls/NotificationContent.qml
    qml/controls/PanelRow.qml qml/controls/SettingSwitch.qml qml/controls/Tip.qml
    qml/controls/TrayIcons.qml qml/controls/TrayMenu.qml)
qt_add_qml_module(shellui
    URI PerspicioShell
    VERSION 1.0
    DEPENDENCIES QtQuick
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/PerspicioShell
    NO_IMPORT_SCAN
    SOURCES
        src/core/dbus.h src/core/listsync.h src/core/safeicon.h src/core/safeicon.cpp src/core/sessionenv.h src/core/sessionenv.cpp
        src/core/settings.h src/core/settings.cpp
        src/core/text.h src/core/text.cpp
        src/apps/appcatalog.h src/apps/appcatalog.cpp
        src/apps/launchermodel.h src/apps/launchermodel.cpp
        src/windows/windowsource.h
        src/windows/kwinwindows.h src/windows/kwinwindows.cpp
        src/windows/dockmodel.h src/windows/dockmodel.cpp
        src/windows/overlap.h src/windows/overlap.cpp
        src/services/audio.h src/services/audio.cpp
        src/services/battery.h src/services/battery.cpp
        src/services/brightness.h src/services/brightness.cpp
        src/services/clock.h src/services/clock.cpp
        src/services/dbusmenu.h src/services/dbusmenu.cpp
        src/services/network.h src/services/network.cpp
        src/services/notifications.h src/services/notifications.cpp
        src/services/session.h src/services/session.cpp
        src/services/tray.h src/services/tray.cpp
        src/services/wallpaper.h src/services/wallpaper.cpp
        src/ui/glyphprovider.h src/ui/glyphprovider.cpp
        src/ui/iconprovider.h src/ui/iconprovider.cpp
        src/ui/shellcontrol.h src/ui/shellcontrol.cpp
        src/ui/themedefaults.h src/ui/themedefaults.cpp
    QML_FILES ${SHELL_QML}
)
target_include_directories(shellui PUBLIC src src/apps src/windows src/services src/ui)
target_compile_definitions(shellui PUBLIC PERSPICIO_SHELL_VERSION="${SHELL_PACKAGE_VERSION}")
target_compile_options(shellui PRIVATE -Wall -Wextra)
target_link_libraries(shellui PUBLIC
    Qt6::Core Qt6::Gui Qt6::DBus Qt6::Qml Qt6::Quick Qt6::QuickControls2
    KF6::ConfigCore KF6::GlobalAccel KF6::KIOGui KF6::NetworkManagerQt KF6::Service KF6::WindowSystem
    KF6::PulseAudioQt Plasma::KWaylandClient)

# ---------- Programa ----------
# A aparência vem do módulo Perspicio.UI (qml6-module-perspicio-ui) e as superfícies da barra e da
# dock, do org.kde.layershell (qml6-module-org-kde-layershell), ambos instalados no sistema.
# MANUAL_FINALIZATION: a etapa final do Qt só procuraria plugins QML para embutir, o que não se aplica
# a bibliotecas compartilhadas do sistema e gera uma dúzia de avisos inofensivos.
qt_add_executable(perspicio-shell MANUAL_FINALIZATION src/main.cpp)
target_link_libraries(perspicio-shell PRIVATE shellui shelluiplugin)

# ---------- Instalação ----------
install(TARGETS perspicio-shell RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/org.perspicioos.shell.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(PROGRAMS session/perspicio-shell-session DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES session/session-perspicio-shell.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
install(FILES session/perspicio-shell.service session/perspicio-shell-session.target
        DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/user)

install(DIRECTORY lockscreen/ DESTINATION ${CMAKE_INSTALL_DATADIR}/plasma/shells/org.perspicioos.shell.lockscreen
        FILES_MATCHING PATTERN "*.qml" PATTERN "*.json")

# ---------- Testes ----------
if(PERSPICIO_SHELL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
