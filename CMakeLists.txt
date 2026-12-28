cmake_minimum_required(VERSION 3.16)
project(CheckDeck CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# The X-Plane SDK 4.4.0 (CHeaders/ and Libraries/). Not in the repository.
if(NOT DEFINED XPLANE_SDK_DIR)
  set(XPLANE_SDK_DIR "${CMAKE_SOURCE_DIR}/SDK")
endif()

# What knows nothing about X-Plane, so that the tests can run all of it, and what talks to X-Plane
set(PLAIN src/Actions.cpp src/AircraftFolder.cpp src/Asked.cpp src/Box.cpp src/Checker.cpp src/Checklist.cpp src/ChecklistWindow.cpp src/Create.cpp src/Edit.cpp src/Editor.cpp src/Eye.cpp
  src/Files.cpp src/Finder.cpp src/Head.cpp src/Import.cpp src/Keys.cpp src/Lines.cpp src/Link.cpp src/Livery.cpp src/Look.cpp src/Offers.cpp src/Overview.cpp src/Phone.cpp src/Pick.cpp src/Profile.cpp
  src/Pull.cpp src/Remote.cpp src/Session.cpp src/Settings.cpp src/Shelf.cpp src/Uses.cpp src/WindowPlace.cpp)
set(XPLANE src/xplane/AircraftReader.cpp src/xplane/AllDatarefs.cpp src/xplane/Banner.cpp src/xplane/Basics.cpp src/xplane/CloseBox.cpp src/xplane/Outline.cpp
  src/xplane/PickWindow.cpp src/xplane/PlainWindow.cpp src/xplane/plugin.cpp src/xplane/RealCockpit.cpp src/xplane/RealCommands.cpp src/xplane/RealHangar.cpp
  src/xplane/RealInside.cpp src/xplane/RealOffers.cpp src/xplane/RealOutside.cpp src/xplane/Ring.cpp src/xplane/WhileLooking.cpp)

add_library(CheckDeck MODULE ${XPLANE} ${PLAIN})
target_include_directories(CheckDeck PRIVATE src "${XPLANE_SDK_DIR}/CHeaders/XPLM")
target_compile_definitions(CheckDeck PRIVATE XPLM200 XPLM210 XPLM300 XPLM301 XPLM303 XPLM400 XPLM410 XPLM411 XPLM420 XPLM430 XPLM440)
set(CHECKDECK_VERSION "own build" CACHE STRING "Shown in Settings and in X-Plane's Log.txt; the Build workflow gives the release's")
target_compile_definitions(CheckDeck PRIVATE CHECKDECK_VERSION="${CHECKDECK_VERSION}")
if(WIN32)
  set(platform win_x64)
  target_compile_definitions(CheckDeck PRIVATE IBM=1 APL=0 LIN=0)
  target_link_libraries(CheckDeck PRIVATE "${XPLANE_SDK_DIR}/Libraries/Win/XPLM_64.lib" ws2_32)
  if(MINGW)   # nothing to install beside the plugin
    target_link_options(CheckDeck PRIVATE -static -static-libgcc -static-libstdc++ -s)
  endif()
elseif(APPLE)
  set(platform mac_x64)
  target_compile_definitions(CheckDeck PRIVATE IBM=0 APL=1 LIN=0)
  target_link_options(CheckDeck PRIVATE -undefined dynamic_lookup)
else()
  set(platform lin_x64)
  target_compile_definitions(CheckDeck PRIVATE IBM=0 APL=0 LIN=1)
endif()
if(NOT MSVC)
  target_compile_options(CheckDeck PRIVATE -Wall -Wextra)
endif()
set_target_properties(CheckDeck PROPERTIES PREFIX "" SUFFIX ".xpl" CXX_VISIBILITY_PRESET hidden
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/CheckDeck/${platform}")

enable_testing()
add_executable(checkdeck_tests tests/tests.cpp tests/action_tests.cpp tests/change_tests.cpp tests/editor_tests.cpp tests/eye_tests.cpp tests/import_tests.cpp tests/livery_tests.cpp
  tests/phone_tests.cpp tests/reading_tests.cpp tests/session_tests.cpp tests/settings_tests.cpp tests/ticking_tests.cpp tests/view_tests.cpp tests/window_tests.cpp ${PLAIN})
target_include_directories(checkdeck_tests PRIVATE src)
if(MINGW)
  target_link_options(checkdeck_tests PRIVATE -static)
endif()
if(WIN32)
  target_link_libraries(checkdeck_tests PRIVATE ws2_32)
endif()
find_package(Threads REQUIRED)
target_link_libraries(CheckDeck PRIVATE Threads::Threads)
target_link_libraries(checkdeck_tests PRIVATE Threads::Threads)
add_test(NAME checkdeck COMMAND checkdeck_tests)
