// CHECK(something true), counted for all test files together.
#pragma once
#include <cstdio>

inline int bad = 0, all = 0;
#define CHECK(x) do { ++all; if (!(x)) { ++bad; std::printf("FAILED %s, line %d: %s\n", __FILE__, __LINE__, #x); } } while (0)

void testView();        // view_tests.cpp
void testSession();     // session_tests.cpp
void testLiveries();    // livery_tests.cpp
void testWindow();      // window_tests.cpp
void testActions();     // action_tests.cpp
void testEditor();      // editor_tests.cpp
void testPhone();       // phone_tests.cpp
void testReading();     // reading_tests.cpp
void testChanges();     // change_tests.cpp
void testImport();      // import_tests.cpp
void testTicking();     // ticking_tests.cpp
void testEye();         // eye_tests.cpp
void testSettings();    // settings_tests.cpp
