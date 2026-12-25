include(CMakeFindDependencyMacro)
if(NOT TARGET Composia::UI)
    find_dependency(Composia 0.4 CONFIG COMPONENTS Controls)
endif()

# A prebuilt theme and the application must use the same Composia SDK.
if(TARGET Composia::Controls)
    get_target_property(_controls_imported Composia::Controls IMPORTED)
    if(_controls_imported AND Composia_VERSION MATCHES "^0[.]4([.]|$)")
        unset(_controls_imported)
        include("${CMAKE_CURRENT_LIST_DIR}/ComposiaWinUI3Targets.cmake")
        return()
    endif()
    unset(_controls_imported)
endif()
set(ComposiaWinUI3_FOUND FALSE)
string(CONCAT ComposiaWinUI3_NOT_FOUND_MESSAGE
    "Use the installed Composia 0.4 SDK with controls. If you build Composia from source, "
    "also build ComposiaWinUI3 from source with FetchContent or add_subdirectory.")
