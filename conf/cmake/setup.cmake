option(CMAKE_AUTOMOC "Handle MOC automatically for Qt targets" ON)
option(CMAKE_AUTORCC "Handle RCC automatically for Qt targets" ON)

# Qt before 6.10 asks CMake for an outdated order of the linked libraries, and CMake 4 warns about it
# for each program. This switch of Qt selects the current order. Other versions of Qt accept it too.
if (NOT DEFINED QT_FORCE_CMP0156_TO_NEW)
    set(QT_FORCE_CMP0156_TO_NEW ON)
endif()

find_package(QT 6.4 NAMES Qt6 REQUIRED COMPONENTS Widgets LinguistTools)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets LinguistTools)

include(FetchContent)

# The executables and the shared libraries they load are built into one folder.
if ("${CMAKE_RUNTIME_OUTPUT_DIRECTORY}" STREQUAL "")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

find_package(areg CONFIG)
if (NOT areg_FOUND)
    # ##################################################################
    # Areg SDK not found as a package, fetching from GitHub.
    # ##################################################################

    # Location of fetched third-party sources (including Areg SDK).
    if (NOT DEFINED AREG_DEPS_DIR OR "${AREG_DEPS_DIR}" STREQUAL "")
        set(AREG_DEPS_DIR "${CMAKE_BINARY_DIR}/packages")
    endif()
    set(FETCHCONTENT_BASE_DIR "${AREG_DEPS_DIR}")

    # Build Areg shared library. A fetched areg builds neither its examples nor its tests.
    set(AREG_LIB_TYPE         shared)

    FetchContent_Declare(
        areg
        GIT_REPOSITORY https://github.com/aregtech/areg-sdk.git
        GIT_TAG "master"
    )
    FetchContent_MakeAvailable(areg)
    message(STATUS ">>> Using Areg SDK sources at '${areg_SOURCE_DIR}'")
else()
    message(STATUS ">>> Found Areg package at '${areg_DIR}'")
endif()

# The document schemas of the Areg SDK, found the same way in its sources and in a package.
get_property(_areg_agent_dir GLOBAL PROPERTY AREG_SDK_AGENT_DIR)
set(LUSAN_AREG_SCHEMA_DIR "${_areg_agent_dir}/tools/schema")
unset(_areg_agent_dir)

if (APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND TARGET areg)
    target_compile_options(areg PRIVATE -Wno-unused-const-variable)
endif()

# ##################################################################
# Qt Advanced Docking System (ADS): dockable Outline/Properties/Toolbar
# that drag/float/tab across the Navigation Window and Design page.
# Fetched from GitHub and built as a shared library: ADS is LGPL-2.1
# ##################################################################
set(ADS_VERSION       "5.0.0")
set(BUILD_STATIC      OFF CACHE BOOL "Build ADS as a static library" FORCE)
set(BUILD_EXAMPLES    OFF CACHE BOOL "Do not build ADS examples"     FORCE)
set(ADS_BUILD_STATIC  OFF CACHE BOOL "Build ADS as a static library" FORCE)
FetchContent_Declare(
    ads
    GIT_REPOSITORY https://github.com/githubuser0xFFFF/Qt-Advanced-Docking-System.git
    GIT_TAG "5.0.0"
)
FetchContent_MakeAvailable(ads)
set(LUSAN_ADS_TARGET "qtadvanceddocking-qt${QT_VERSION_MAJOR}")
message(STATUS ">>> Fetched Qt-Advanced-Docking-System ${ADS_VERSION}; target '${LUSAN_ADS_TARGET}'")

# Windows finds a library beside the executable. Building it there makes every program start,
# also when the application itself is not built.
if (WIN32 AND TARGET ${LUSAN_ADS_TARGET})
    set_target_properties(${LUSAN_ADS_TARGET} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
endif()

# ADS is vendored third-party code, its own build may warn.
# Lusan targets keeping full compiler warnings.
if (TARGET ${LUSAN_ADS_TARGET})
    if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${LUSAN_ADS_TARGET} PRIVATE -w)
    elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(${LUSAN_ADS_TARGET} PRIVATE /W0)
    endif()
endif()

message(STATUS "-------------------- CMakeLists Status Report Begin --------------------")
message(STATUS "LUSAN: >>> Qt Version = \'${QT_VERSION_MAJOR}\'")
message(STATUS "LUSAN: >>> CMAKE_PREFIX_PATH = ${CMAKE_PREFIX_PATH}")
message(STATUS "-------------------- CMakeLists Status Report End ----------------------")
message(STATUS CMAKE_SOURCE_DIR = ${CMAKE_SOURCE_DIR})
