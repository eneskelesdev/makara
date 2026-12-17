# SPDX-License-Identifier: GPL-3.0-or-later
# The .deb for Ubuntu 26.04 (amd64): cmake --build --preset release && cpack --preset deb
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME makara)
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/packages")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
    OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "eneskelesdev <117015622+eneskelesdev@users.noreply.github.com>")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/eneskelesdev/makara")
set(CPACK_DEBIAN_PACKAGE_SECTION video)
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
"Shows your own film and series files as a poster library and plays them with
mpv. Works with folders on external disks, remembers where you stopped and
finds subtitles. No server is needed.")
# Linked libraries are found by dpkg-shlibdeps. The rest is loaded at run time: QML modules (the imports in qml/) and
# Qt plugins (SQLite driver, SVG images, Wayland), and the interface font.
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    qml6-module-qtquick
    qml6-module-qtquick-window
    qml6-module-qtquick-controls
    qml6-module-qtquick-layouts
    qml6-module-qtquick-templates
    qml6-module-qtquick-effects
    qml6-module-qtquick-dialogs
    qml6-module-qtquick-shapes
    qml6-module-qtqml-models
    qml6-module-qtqml-workerscript
    libqt6sql6-sqlite
    qt6-svg-plugins
    qt6-wayland
    fonts-ubuntu
)
list(JOIN CPACK_DEBIAN_PACKAGE_DEPENDS ", " CPACK_DEBIAN_PACKAGE_DEPENDS)
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "gnome-keyring, qt6-gtk-platformtheme, va-driver-all")
include(CPack)
