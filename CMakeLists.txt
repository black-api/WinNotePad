cmake_minimum_required(VERSION 3.16)
project(WinNotePad VERSION 11.2609.11.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets PrintSupport)

set(WINNOTEPAD_SOURCES
    src/theme.h
    src/theme.cpp
    src/icons.h
    src/icons.cpp
    src/fonts.h
    src/uistrings.h
    src/uistrings.cpp
    src/controls.h
    src/controls.cpp
    src/editor.h
    src/editor.cpp
    src/chrome.h
    src/chrome.cpp
    src/findpanel.h
    src/findpanel.cpp
    src/settings.h
    src/settings.cpp
    src/dialog.h
    src/dialog.cpp
    src/notepadwindow.h
    src/notepadwindow.cpp
)

qt_add_executable(wnotepad
    src/main.cpp
    ${WINNOTEPAD_SOURCES}
    resources.qrc
)
target_include_directories(wnotepad PRIVATE src)
target_link_libraries(wnotepad PRIVATE Qt6::Widgets Qt6::PrintSupport)

if(MSVC)
    target_compile_options(wnotepad PRIVATE /W4 /permissive-)
else()
    target_compile_options(wnotepad PRIVATE -Wall -Wextra)
endif()

if(WIN32)
    set_target_properties(wnotepad PROPERTIES WIN32_EXECUTABLE TRUE)
    file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/NotepadAppList.ico"
         WINNOTEPAD_ICO_NATIVE)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/winnotePad.rc"
         "IDI_ICON1 ICON \"${WINNOTEPAD_ICO_NATIVE}\"\n")
    target_sources(wnotepad PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/winnotePad.rc")
endif()

if(APPLE)
    set_target_properties(wnotepad PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "WinNotePad"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.winnotePad"
        MACOSX_BUNDLE_BUNDLE_VERSION "11.2609.11.0"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "11.2609.11.0"
        MACOSX_BUNDLE_ICON_FILE "NotepadAppList.icns"
    )
    set_source_files_properties(assets/NotepadAppList.icns
        PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    target_sources(wnotepad PRIVATE assets/NotepadAppList.icns)
endif()

install(TARGETS wnotepad
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

option(WINNOTEPAD_BUILD_TESTS "Build the Qt smoke tests (requires Qt6 Test)" OFF)
if(WINNOTEPAD_BUILD_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    add_executable(wnotepadTests
        tests/smoke_test.cpp
        ${WINNOTEPAD_SOURCES}
        resources.qrc
    )
    target_include_directories(wnotepadTests PRIVATE src)
    target_link_libraries(wnotepadTests PRIVATE Qt6::Widgets Qt6::PrintSupport Qt6::Test)
    if(MSVC)
        target_compile_options(wnotepadTests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(wnotepadTests PRIVATE -Wall -Wextra)
    endif()

    enable_testing()
    add_test(NAME wnotepadSmoke COMMAND wnotepadTests)
    if(UNIX)
        set_tests_properties(wnotepadSmoke PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endif()