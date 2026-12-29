# Prefer the application's target, then an installed SDK, then the tested source revision.
if(NOT TARGET Composia::UI AND NOT FETCHCONTENT_SOURCE_DIR_COMPOSIA)
    find_package(Composia 0.4 CONFIG QUIET COMPONENTS Controls)
    if(TARGET Composia::Controls)
        # An SDK sets this in directory scope. A source build uses the cache.
        if(NOT PROJECT_IS_TOP_LEVEL)
            set(COMPOSIA_MANIFEST "${COMPOSIA_MANIFEST}" PARENT_SCOPE)
        endif()
        return()
    endif()
endif()

if(TARGET Composia::UI OR (DEFINED COMPOSIA_BUILD_CONTROLS AND NOT COMPOSIA_BUILD_CONTROLS))
    message(FATAL_ERROR "${PROJECT_NAME} requires Composia::Controls. "
        "Build Composia 0.4 with COMPOSIA_BUILD_CONTROLS=ON or install its controls feature.")
endif()

find_package(wil CONFIG QUIET)
find_package(cppwinrt CONFIG QUIET)
if(NOT wil_FOUND OR NOT cppwinrt_FOUND)
    message(FATAL_ERROR "Composia needs the wil and cppwinrt CMake packages. "
        "Add both to vcpkg.json and configure with the vcpkg toolchain, "
        "or set CMAKE_PREFIX_PATH to their installation prefix.")
endif()

include(FetchContent)
FetchContent_Declare(composia
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia.git
    GIT_TAG 93e7dd88c08e858007bf8df0a2463f3e6d45f0b6
    GIT_SUBMODULES "")

# An installed theme must be able to resolve its public dependency.
if(COMPOSIA_WINDOWSCLASSIC_INSTALL)
    set(COMPOSIA_INSTALL ON)
endif()
FetchContent_MakeAvailable(composia)
if(NOT TARGET Composia::Controls)
    message(FATAL_ERROR "${PROJECT_NAME} needs Composia 0.4 with controls. "
        "Check FETCHCONTENT_SOURCE_DIR_COMPOSIA and COMPOSIA_BUILD_CONTROLS.")
endif()
