cmake_minimum_required(VERSION 3.21)
project(jellyplex-stream LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Concurrent Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB jellyplex-stream_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM jellyplex-stream_sources ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)
add_library(jellyplex-stream_core STATIC ${jellyplex-stream_sources})
target_include_directories(jellyplex-stream_core PUBLIC src)
target_link_libraries(jellyplex-stream_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Concurrent)
target_compile_options(jellyplex-stream_core PUBLIC -Wall -Wextra)

add_executable(jellyplex-stream src/main.cpp src/resources.qrc)
target_link_libraries(jellyplex-stream PRIVATE jellyplex-stream_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(jellyplex-stream_tests tests/jellyplex-stream_tests.cpp src/resources.qrc)
target_link_libraries(jellyplex-stream_tests PRIVATE jellyplex-stream_core Qt6::Test)
add_test(NAME jellyplex-stream_tests COMMAND jellyplex-stream_tests)
set_tests_properties(jellyplex-stream_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS jellyplex-stream RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/jellyplex-stream.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/jellyplex-stream.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/jellyplex-stream)
