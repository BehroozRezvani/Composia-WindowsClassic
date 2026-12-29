cmake_minimum_required(VERSION 3.25)
project(ComposiaWindowsClassic VERSION 0.1.3 LANGUAGES CXX)

option(COMPOSIA_WINDOWSCLASSIC_GALLERY "Build the interactive control gallery" ${PROJECT_IS_TOP_LEVEL})
option(COMPOSIA_WINDOWSCLASSIC_TESTS "Build renderer tests" ${PROJECT_IS_TOP_LEVEL})
option(COMPOSIA_WINDOWSCLASSIC_INSTALL "Install the library and CMake package" ${PROJECT_IS_TOP_LEVEL})

if(PROJECT_IS_TOP_LEVEL AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
if(NOT TARGET Composia::Controls)
    include(cmake/Composia.cmake)
endif()

include(cmake/RequireComposia.cmake)
if(_windowsclassic_error)
    message(FATAL_ERROR "${_windowsclassic_error}")
endif()

include(GNUInstallDirs)
add_library(ComposiaWindowsClassic STATIC
    src/Theme.cpp
    src/Motion.cpp
    src/Drawing.cpp
    src/Button.cpp
    src/Choice.cpp
    src/Range.cpp
    src/Progress.cpp
    src/TextBox.cpp
    src/List.cpp
    src/Picker.cpp
    src/Window.cpp
)
add_library(Composia::WindowsClassic ALIAS ComposiaWindowsClassic)
set_target_properties(ComposiaWindowsClassic PROPERTIES EXPORT_NAME WindowsClassic DEBUG_POSTFIX d)
target_compile_features(ComposiaWindowsClassic PUBLIC cxx_std_23)
target_compile_options(ComposiaWindowsClassic PRIVATE /W4)
target_include_directories(ComposiaWindowsClassic PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(ComposiaWindowsClassic PUBLIC Composia::Controls PRIVATE dxguid dwmapi)

if(COMPOSIA_WINDOWSCLASSIC_GALLERY)
    add_executable(windowsclassic-gallery WIN32 gallery/main.cpp ${COMPOSIA_MANIFEST})
    target_link_libraries(windowsclassic-gallery PRIVATE Composia::WindowsClassic)
    target_compile_options(windowsclassic-gallery PRIVATE /W4 /utf-8)
endif()

if(COMPOSIA_WINDOWSCLASSIC_TESTS)
    enable_testing()
    add_executable(windowsclassic-tests tests/main.cpp ${COMPOSIA_MANIFEST})
    target_link_libraries(windowsclassic-tests PRIVATE Composia::WindowsClassic)
    add_test(NAME windowsclassic COMMAND windowsclassic-tests)
    add_test(NAME windowsclassic-warp COMMAND windowsclassic-tests --warp)
    if(TARGET windowsclassic-gallery)
        add_test(NAME gallery COMMAND windowsclassic-gallery --smoke)
        add_test(NAME gallery-warp COMMAND windowsclassic-gallery --smoke-warp)
    endif()
    option(COMPOSIA_WINDOWSCLASSIC_DESKTOP_TESTS "Run popup tests on an isolated desktop" OFF)
    if(COMPOSIA_WINDOWSCLASSIC_DESKTOP_TESTS)
        add_test(NAME windowsclassic-popup COMMAND windowsclassic-tests --desktop)
        add_test(NAME windowsclassic-popup-warp COMMAND windowsclassic-tests --desktop-warp)
        set_tests_properties(windowsclassic-popup windowsclassic-popup-warp PROPERTIES LABELS desktop RUN_SERIAL TRUE TIMEOUT 30)
    endif()
endif()

if(COMPOSIA_WINDOWSCLASSIC_INSTALL)
    include(CMakePackageConfigHelpers)
    include(cmake/SdkHeaders.cmake)
    _windowsclassic_sdk_headers(_windowsclassic_headers)
    if(NOT _windowsclassic_headers)
        message(FATAL_ERROR "Cannot locate Composia headers for the installed package.")
    endif()
    configure_file(cmake/ComposiaWindowsClassicConfig.cmake.in ComposiaWindowsClassicConfig.cmake @ONLY)

    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ComposiaWindowsClassic")
    install(TARGETS ComposiaWindowsClassic EXPORT ComposiaWindowsClassicTargets)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/ComposiaWindowsClassic)
    install(EXPORT ComposiaWindowsClassicTargets NAMESPACE Composia:: DESTINATION ${package_dir})
    write_basic_package_version_file(ComposiaWindowsClassicConfigVersion.cmake COMPATIBILITY SameMinorVersion)
    install(FILES cmake/RequireComposia.cmake cmake/SdkHeaders.cmake
        "${CMAKE_CURRENT_BINARY_DIR}/ComposiaWindowsClassicConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/ComposiaWindowsClassicConfigVersion.cmake" DESTINATION ${package_dir})
endif()
