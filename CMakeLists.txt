cmake_minimum_required(VERSION 3.21)
project(aikku-database LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Sql DBus Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB aikku_database_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM aikku_database_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(aikku-database_core STATIC ${aikku_database_sources})
target_include_directories(aikku-database_core PUBLIC src)
target_link_libraries(aikku-database_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Sql Qt6::DBus
  PkgConfig::SODIUM)
target_compile_options(aikku-database_core PUBLIC -Wall -Wextra)

add_executable(aikku-database src/main.cpp src/resources.qrc)
target_link_libraries(aikku-database PRIVATE aikku-database_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(aikku-database_tests tests/aikku-database_tests.cpp src/resources.qrc)
target_link_libraries(aikku-database_tests PRIVATE aikku-database_core Qt6::Test)
add_test(NAME aikku-database_tests COMMAND aikku-database_tests)
set_tests_properties(aikku-database_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
# Flatpak overrides AIKKU_APP_ID with its reverse-DNS application ID.
set(AIKKU_APP_ID "aikku-database" CACHE STRING "Desktop entry and icon ID")

include(GNUInstallDirs)
install(TARGETS aikku-database RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(AIKKU_APP_ID STREQUAL "aikku-database")
  install(FILES share/aikku-database.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES share/aikku-database.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
else()
  file(READ share/aikku-database.desktop _desktop_content)
  string(REPLACE "Icon=aikku-database" "Icon=${AIKKU_APP_ID}" _desktop_content "${_desktop_content}")
  string(REPLACE "StartupWMClass=aikku-database" "StartupWMClass=${AIKKU_APP_ID}" _desktop_content "${_desktop_content}")
  file(WRITE "${CMAKE_BINARY_DIR}/${AIKKU_APP_ID}.desktop" "${_desktop_content}")
  install(FILES "${CMAKE_BINARY_DIR}/${AIKKU_APP_ID}.desktop" DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES share/aikku-database.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME "${AIKKU_APP_ID}.svg")
endif()
install(FILES share/io.github.philippe_nougaillon.AikkuDatabase.metainfo.xml
  DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/aikku-database)
