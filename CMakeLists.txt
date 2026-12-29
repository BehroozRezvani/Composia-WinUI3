cmake_minimum_required(VERSION 3.25)
project(ComposiaWinUI3 VERSION 0.1.5 LANGUAGES CXX)

option(COMPOSIA_WINUI3_GALLERY "Build the interactive control gallery" ${PROJECT_IS_TOP_LEVEL})
option(COMPOSIA_WINUI3_TESTS "Build renderer tests" ${PROJECT_IS_TOP_LEVEL})
option(COMPOSIA_WINUI3_INSTALL "Install the library and CMake package" ${PROJECT_IS_TOP_LEVEL})

if(PROJECT_IS_TOP_LEVEL AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
if(NOT TARGET Composia::Controls)
    include(cmake/Composia.cmake)
endif()

# A parent can supply Controls from either a subproject or an installed package.
get_target_property(controls_dir Composia::Controls SOURCE_DIR)
get_directory_property(controls_version DIRECTORY "${controls_dir}" DEFINITION Composia_VERSION)
if(controls_version AND controls_version VERSION_LESS 0.4)
    message(FATAL_ERROR "${PROJECT_NAME} requires Composia 0.4. "
        "Update the app's Composia dependency (found ${controls_version}) or let the theme fetch it.")
endif()

include(GNUInstallDirs)
add_library(ComposiaWinUI3 STATIC
    src/Theme.cpp
    src/Drawing.cpp
    src/Motion.cpp
    src/Button.cpp
    src/Choice.cpp
    src/Range.cpp
    src/Progress.cpp
    src/TextBox.cpp
    src/List.cpp
    src/Picker.cpp
    src/Window.cpp
)
add_library(Composia::WinUI3 ALIAS ComposiaWinUI3)
set_target_properties(ComposiaWinUI3 PROPERTIES EXPORT_NAME WinUI3 DEBUG_POSTFIX d)
target_compile_features(ComposiaWinUI3 PUBLIC cxx_std_23)
target_compile_options(ComposiaWinUI3 PRIVATE /W4)
target_include_directories(ComposiaWinUI3 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(ComposiaWinUI3 PUBLIC Composia::Controls PRIVATE dxguid dwmapi)

if(COMPOSIA_WINUI3_GALLERY)
    add_executable(winui3-gallery WIN32 gallery/main.cpp ${COMPOSIA_MANIFEST})
    target_link_libraries(winui3-gallery PRIVATE Composia::WinUI3)
endif()

if(COMPOSIA_WINUI3_TESTS)
    enable_testing()
    add_executable(winui3-tests tests/main.cpp ${COMPOSIA_MANIFEST})
    target_link_libraries(winui3-tests PRIVATE Composia::WinUI3)
    add_test(NAME winui3 COMMAND winui3-tests)
    add_test(NAME winui3-warp COMMAND winui3-tests --warp)
    option(COMPOSIA_WINUI3_DESKTOP_TESTS "Enable popup tests that require an isolated desktop" OFF)
    if(COMPOSIA_WINUI3_DESKTOP_TESTS)
        add_test(NAME winui3-dropdown COMMAND winui3-tests --desktop)
        set_tests_properties(winui3-dropdown PROPERTIES LABELS desktop RUN_SERIAL TRUE TIMEOUT 30)
    endif()
    if(TARGET winui3-gallery)
        add_test(NAME gallery COMMAND winui3-gallery --smoke)
    endif()
endif()

if(COMPOSIA_WINUI3_INSTALL)
    include(CMakePackageConfigHelpers)
    include(cmake/SdkHeaders.cmake)
    _winui3_sdk_headers(_winui3_headers)
    if(NOT _winui3_headers)
        message(FATAL_ERROR "Cannot locate Composia headers for the installed package.")
    endif()
    configure_file(cmake/ComposiaWinUI3Config.cmake.in ComposiaWinUI3Config.cmake @ONLY)

    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ComposiaWinUI3")
    install(TARGETS ComposiaWinUI3 EXPORT ComposiaWinUI3Targets)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/ComposiaWinUI3)
    install(EXPORT ComposiaWinUI3Targets NAMESPACE Composia:: DESTINATION ${package_dir})
    write_basic_package_version_file(ComposiaWinUI3ConfigVersion.cmake COMPATIBILITY SameMinorVersion)
    install(FILES cmake/SdkHeaders.cmake
        "${CMAKE_CURRENT_BINARY_DIR}/ComposiaWinUI3Config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/ComposiaWinUI3ConfigVersion.cmake" DESTINATION ${package_dir})
endif()
