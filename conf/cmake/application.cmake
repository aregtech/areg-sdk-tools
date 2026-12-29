# ###########################################################################
# Lusan application assembly.
#
# Everything needed to turn the Lusan sources into a running application lives here, so that
# this repository and any project that builds an application from these sources share one
# implementation of it.
#
# Usage:
#   include("<lusan root>/conf/cmake/application.cmake")
#   lusan_setup_dependencies()
#   include("${LUSAN_BASE}/CMakeLists.txt")      # fills LUSAN_SRC, LUSAN_HDR, ...
#   lusan_add_application(myapp SOURCES ... )
# ###########################################################################

# The root of the Lusan sources, found from the location of this file.
get_filename_component(LUSAN_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

# ###########################################################################
# macro ......: lusan_setup_dependencies
# usage ......: lusan_setup_dependencies()
# ###########################################################################
#
# \brief    Resolves Qt, the Areg SDK and the docking library, and sets the variables the
#           Lusan source lists and `lusan_add_application` expect: LUSAN_ROOT, LUSAN_BASE,
#           LUSAN_CMAKE_CONFIG, LUSAN_THIRDPARTY, LUSAN_ADS_TARGET and LUSAN_EDITION.
# \note     Call once, from a directory scope, before any target is created.
#
macro(lusan_setup_dependencies)

    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTORCC ON)

    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)

    set(LUSAN_CMAKE_CONFIG  "${LUSAN_ROOT}/conf/cmake")
    set(LUSAN_BASE          "${LUSAN_ROOT}/sources")
    set(LUSAN_THIRDPARTY    "${LUSAN_ROOT}/thirdparty")

    set(LUSAN_SRC)
    set(LUSAN_HDR)
    set(LUSAN_RES)
    set(LUSAN_TRANS)

    include("${LUSAN_CMAKE_CONFIG}/edition.cmake")
    include("${LUSAN_CMAKE_CONFIG}/setup.cmake")

    if (NOT ${QT_VERSION_MAJOR} GREATER_EQUAL 6)
        message(FATAL_ERROR "LUSAN: >>> You should use QT version 6 or newer to compile this project")
    endif()

    include_directories(${LUSAN_BASE})
    include_directories(${LUSAN_THIRDPARTY})

    # The Windows application icon is compiled from a resource script.
    if (WIN32)
        enable_language(RC)
    endif()

    get_target_property(_qt_bin_dir Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qt_bin_dir}" DIRECTORY)

endmacro(lusan_setup_dependencies)

# ###########################################################################
# function ...: lusan_source_revision
# usage ......: lusan_source_revision(<directory> <out_var>)
# ###########################################################################
#
# \brief    Sets the out variable to the git description of the checkout in the directory,
#           with a "-dirty" suffix if it has local changes. Empty if it is not a git checkout.
#
function(lusan_source_revision directory out_var)

    set(_revision)
    find_package(Git QUIET)
    if (Git_FOUND AND EXISTS "${directory}/.git")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${directory}" describe --tags --always --dirty
            OUTPUT_VARIABLE _revision
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
    endif()

    set(${out_var} "${_revision}" PARENT_SCOPE)

endfunction(lusan_source_revision)

# ###########################################################################
# function ...: lusan_place_offscreen_plugin
# usage ......: lusan_place_offscreen_plugin()
# ###########################################################################
#
# \brief    Places the offscreen platform plugin of Qt beside the executables, for the tests
#           that drive real widgets. windeployqt installs only the plugins the application needs,
#           and without this one such a test aborts before main behind a dialog that names no
#           test. Copied while configuring, because windeployqt resets the plugin directory
#           whenever it runs and a step tied to the application does not run when only the
#           tests are rebuilt. Does nothing on other systems.
#
function(lusan_place_offscreen_plugin)

    if (NOT WIN32)
        return()
    endif()

    if (CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(_plugin "qoffscreend.dll")
    else()
        set(_plugin "qoffscreen.dll")
    endif()

    set(_source "${_qt_bin_dir}/../plugins/platforms/${_plugin}")
    if (EXISTS "${_source}")
        file(COPY "${_source}" DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/platforms")
        message(STATUS "LUSAN: >>> ${_plugin} placed beside the executable for the widget tests")
    else()
        message(WARNING "LUSAN: ${_source} was not found. The widget tests abort "
                        "before main until it is placed beside the executable.")
    endif()

endfunction(lusan_place_offscreen_plugin)

# ###########################################################################
# function ...: lusan_use_utf8_paths
# usage ......: lusan_use_utf8_paths(<target>)
# ###########################################################################
#
# \brief    Makes UTF-8 the code page of a program on Windows, so the framework and Lusan mean the
#           same file when a path has letters outside of ASCII. Other systems need nothing.
# \param    target          The program.
#
function(lusan_use_utf8_paths target)

    if (MSVC)
        target_sources(${target} PRIVATE "${LUSAN_BASE}/lusan/res/lusan.manifest")
    elseif (WIN32)
        # Other compilers take the manifest as a resource: 1 is its place in a program, 24 its type.
        set(_manifest "${CMAKE_CURRENT_BINARY_DIR}/lusan-manifest.rc")
        file(CONFIGURE OUTPUT "${_manifest}" CONTENT "1 24 \"${LUSAN_BASE}/lusan/res/lusan.manifest\"\n" @ONLY)
        target_sources(${target} PRIVATE "${_manifest}")
    endif()

endfunction(lusan_use_utf8_paths)

# ###########################################################################
# function ...: lusan_add_core
# usage ......: lusan_add_core(<target>)
# ###########################################################################
#
# \brief    Compiles the Lusan sources once, for the application and for every test. Creates
#           the library `<target>_core` with all sources except the entry point, and the
#           object library `<target>_resources` with the compiled-in resources. Sets
#           LUSAN_CORE_TARGET and LUSAN_RESOURCES_TARGET in the caller.
# \param    target          The name of the application the libraries belong to.
# \note     The core is a static library. With LUSAN_CORE_SHARED=ON it is a shared one, so the test
#           programs of a sanitizer build do not hold a copy each. Not for Windows, the core
#           exports no symbols, and not for a package, the library is not installed.
# \note     The common Qt headers are precompiled. Configure with
#           CMAKE_DISABLE_PRECOMPILE_HEADERS=ON to check that each file includes what it uses.
#
function(lusan_add_core target)

    set(_core       "${target}_core")
    set(_resources  "${target}_resources")
    set(_edition    "${LUSAN_BASE}/lusan/app/NEAppEdition.cpp")

    set(_core_sources ${LUSAN_SRC})
    list(REMOVE_ITEM _core_sources "${LUSAN_BASE}/lusan/app/main.cpp")

    option(LUSAN_CORE_SHARED "Build the Lusan core as a shared library, for the tests" OFF)
    if (LUSAN_CORE_SHARED AND WIN32)
        message(FATAL_ERROR "LUSAN: LUSAN_CORE_SHARED is not supported on Windows")
    endif()

    set(_core_type STATIC)
    if (LUSAN_CORE_SHARED)
        set(_core_type SHARED)
    endif()

    add_library(${_core} ${_core_type} ${LUSAN_HDR} ${_core_sources})
    target_include_directories(${_core} PUBLIC ${LUSAN_BASE} ${LUSAN_THIRDPARTY})
    target_link_libraries(${_core} PUBLIC
        Qt${QT_VERSION_MAJOR}::Widgets
        areg::areg
        areg::aregextend
        areg::areglogger
        ${LUSAN_ADS_TARGET}
    )
    target_precompile_headers(${_core} PRIVATE
        <QtCore/QDir>
        <QtCore/QFileInfo>
        <QtCore/QHash>
        <QtCore/QList>
        <QtCore/QObject>
        <QtCore/QRegularExpression>
        <QtCore/QSet>
        <QtCore/QString>
        <QtCore/QStringList>
        <QtCore/QTimer>
        <QtCore/QXmlStreamReader>
        <QtCore/QXmlStreamWriter>
        <QtGui/QAction>
        <QtGui/QIcon>
        <QtGui/QPainter>
        <QtWidgets/QApplication>
        <QtWidgets/QComboBox>
        <QtWidgets/QHBoxLayout>
        <QtWidgets/QLabel>
        <QtWidgets/QLineEdit>
        <QtWidgets/QMenu>
        <QtWidgets/QPlainTextEdit>
        <QtWidgets/QToolButton>
        <QtWidgets/QVBoxLayout>
        <QtWidgets/QWidget>
    )

    # The build information of the About box, read when the project is configured. Only this
    # file is compiled again when a value changes.
    lusan_source_revision("${LUSAN_ROOT}" _source_revision)
    set(_areg_revision)
    if (DEFINED areg_SOURCE_DIR)
        lusan_source_revision("${areg_SOURCE_DIR}" _areg_revision)
    elseif (DEFINED areg_VERSION)
        set(_areg_revision "${areg_VERSION}")
    endif()

    set_source_files_properties("${_edition}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    set_property(SOURCE "${_edition}" PROPERTY COMPILE_DEFINITIONS
        LUSAN_EDITION="${LUSAN_EDITION}"
        LUSAN_APP_VERSION="${PROJECT_VERSION}"
        LUSAN_LICENSE="${LUSAN_LICENSE}"
        LUSAN_COPYRIGHT_YEARS="${LUSAN_COPYRIGHT_YEARS}"
        LUSAN_HOMEPAGE_URL="${PROJECT_HOMEPAGE_URL}"
        LUSAN_DOCUMENTATION_URL="${LUSAN_DOCUMENTATION_URL}"
        LUSAN_GETTING_STARTED_URL="${LUSAN_GETTING_STARTED_URL}"
        LUSAN_RELEASE_NOTES_URL="${LUSAN_RELEASE_NOTES_URL}"
        LUSAN_ISSUES_URL="${LUSAN_ISSUES_URL}"
        LUSAN_SOURCE_REVISION="${_source_revision}"
        LUSAN_AREG_REVISION="${_areg_revision}"
    )

    # An object library, because resources in a static library are dropped by the linker.
    add_library(${_resources} OBJECT ${LUSAN_RES})
    set_target_properties(${_resources} PROPERTIES LINKER_LANGUAGE CXX)
    target_link_libraries(${_resources} PRIVATE Qt${QT_VERSION_MAJOR}::Core)

    set(LUSAN_CORE_TARGET       "${_core}"      PARENT_SCOPE)
    set(LUSAN_RESOURCES_TARGET  "${_resources}" PARENT_SCOPE)

endfunction(lusan_add_core)

# ###########################################################################
# function ...: lusan_add_application
# usage ......: lusan_add_application(<target> [PUBLISHER <name>] [SOURCES ...] [HEADERS ...] [RESOURCES ...]
#                                              [TRANSLATIONS ...] [INCLUDES ...] [DEFINES ...]
#                                              [LIBRARIES ...] [LICENSE_DIRS ...])
# ###########################################################################
#
# \brief    Creates a Lusan application target from the Lusan sources plus the given additions,
#           links it, deploys the Qt and docking runtime beside it, copies the configuration,
#           schemas and license notices, and adds the Linux desktop integration.
# \param    target          The name of the executable target to create.
# \param    PUBLISHER       The company name in the Windows file properties, the owner by default.
# \param    SOURCES         Extra `.cpp` files compiled into the target.
# \param    HEADERS         Extra headers listed with the target.
# \param    RESOURCES       Extra `.qrc` files.
# \param    TRANSLATIONS    Extra `.ts` files.
# \param    INCLUDES        Extra include directories, also scanned for translatable strings.
# \param    DEFINES         Extra private compile definitions.
# \param    LIBRARIES       Extra private link libraries.
# \param    LICENSE_DIRS    Extra directories whose content is copied and installed next to
#                           the executable.
# \note     Call `lusan_setup_dependencies()` and include the Lusan source lists first.
#           Sets LUSAN_CORE_TARGET and LUSAN_RESOURCES_TARGET in the caller, see `lusan_add_core`.
#
function(lusan_add_application target)

    cmake_parse_arguments(LA "" "PUBLISHER"
                          "SOURCES;HEADERS;RESOURCES;TRANSLATIONS;INCLUDES;DEFINES;LIBRARIES;LICENSE_DIRS"
                          ${ARGN})
    if (NOT LA_PUBLISHER)
        set(LA_PUBLISHER "Artak Avetyan (Aregtech)")
    endif()

    set(_translations   ${LUSAN_TRANS}  ${LA_TRANSLATIONS})

    # The copyright years, from the first release to the year of the build.
    string(TIMESTAMP _build_year "%Y" UTC)
    set(LUSAN_COPYRIGHT_YEARS "${LUSAN_COPYRIGHT_FIRST_YEAR}-${_build_year}")

    # Per-platform application icon source: an .rc embedding the .ico and the version information
    # on Windows, and the .icns bundled into Resources on macOS. Linux uses the runtime QIcon plus
    # an installed .desktop entry and hicolor icons (see the install rules below). All are baked
    # from res/logo/lusan.svg by tools/make-icons.py.
    set(_app_icon)
    if (WIN32)
        set(LUSAN_RC_ICON "${LUSAN_BASE}/lusan/res/logo/lusan.ico")
        set(LUSAN_RC_NAME "${target}")
        set(LUSAN_RC_PUBLISHER "${LA_PUBLISHER}")
        set(LUSAN_RC_DESCRIPTION "Lusan ${LUSAN_EDITION}")
        set(_app_icon "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
        configure_file("${LUSAN_BASE}/lusan/res/logo/lusan.rc.in" "${_app_icon}" @ONLY)
    elseif (APPLE)
        set(_app_icon "${LUSAN_BASE}/lusan/res/logo/lusan.icns")
        set_source_files_properties("${_app_icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    endif()

    lusan_add_core(${target})
    set(LUSAN_CORE_TARGET       "${LUSAN_CORE_TARGET}"      PARENT_SCOPE)
    set(LUSAN_RESOURCES_TARGET  "${LUSAN_RESOURCES_TARGET}" PARENT_SCOPE)

    # The application takes every object of the core, whether or not something refers to it.
    set(_target_sources
        ${_translations}
        ${LA_RESOURCES}
        ${LA_HEADERS}
        ${LUSAN_BASE}/lusan/app/main.cpp
        ${LA_SOURCES}
        $<TARGET_OBJECTS:${LUSAN_CORE_TARGET}>
        $<TARGET_OBJECTS:${LUSAN_RESOURCES_TARGET}>
    )
    if (_app_icon)
        list(APPEND _target_sources "${_app_icon}")
    endif()

    qt_create_translation(QM_FILES ${LUSAN_ROOT} ${LA_INCLUDES} ${_translations})
    qt_add_executable(${target} MANUAL_FINALIZATION ${_target_sources})
    lusan_use_utf8_paths(${target})

    target_include_directories(${target} PRIVATE ${LUSAN_BASE} ${LUSAN_THIRDPARTY} ${LA_INCLUDES})
    target_compile_definitions(${target} PRIVATE ${LA_DEFINES})
    target_link_libraries(${target} PRIVATE
        Qt${QT_VERSION_MAJOR}::Widgets
        areg::areg
        areg::aregextend
        areg::areglogger
        ${LUSAN_ADS_TARGET}
        ${LA_LIBRARIES}
    )

    # Copies the Areg runtime libraries and the default 'config/areg.init' beside the executable.
    # Skipped on macOS: a file in 'Contents/MacOS' of the bundle breaks its code signature.
    if (NOT APPLE)
        aregDeployRuntime(${target})
    endif()

    # The folder of the delivered files: beside the executable, or the resources of the bundle.
    if (APPLE)
        set(_delivery_dir "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Resources")
    else()
        set(_delivery_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    endif()

    # The logging configuration of the application.
    add_custom_command( TARGET ${target} POST_BUILD
                        COMMAND ${CMAKE_COMMAND} -E make_directory "${_delivery_dir}/config"
                        COMMAND ${CMAKE_COMMAND} -E copy "${LUSAN_BASE}/lusan/res/lusan.init" "${_delivery_dir}/config/lusan.init"
                        VERBATIM)

    # Qt and ADS are LGPL and distributed as shared libraries, ship their license texts.
    foreach(_license_dir "${LUSAN_ROOT}/licenses" ${LA_LICENSE_DIRS})
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${_license_dir}" "${_delivery_dir}/licenses"
            COMMENT "Copying third-party license notices"
            VERBATIM)
    endforeach()

    # The source code of the docking library goes with its binary, as its license asks for.
    FetchContent_GetProperties(ads SOURCE_DIR _ads_dir)
    set(_ads_source "${CMAKE_BINARY_DIR}/Qt-Advanced-Docking-System-source.tar.gz")
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E tar czf "${_ads_source}" src cmake CMakeLists.txt LICENSE gnu-lgpl-v2.1.md README.md
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_ads_source}" "${_delivery_dir}/licenses/Qt-Advanced-Docking-System-source.tar.gz"
        WORKING_DIRECTORY "${_ads_dir}"
        COMMENT "Packing the source code of the docking library"
        VERBATIM)

    # The Apache license and its notice travel with any redistribution of these sources.
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${LUSAN_ROOT}/LICENSE" "${_delivery_dir}/licenses/LICENSE"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${LUSAN_ROOT}/NOTICE"  "${_delivery_dir}/licenses/NOTICE"
        VERBATIM)

    # The document schemas travel with the Areg SDK. An SDK built before they existed does not carry
    # them, and Lusan must build and run either way, so their absence is a status line and nothing more.
    if (EXISTS "${LUSAN_AREG_SCHEMA_DIR}")
        message(STATUS ">>> Document schemas found at '${LUSAN_AREG_SCHEMA_DIR}', copying beside the executable")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${LUSAN_AREG_SCHEMA_DIR}" "${_delivery_dir}/schema"
            COMMENT "Copying document schemas"
            VERBATIM)
    else()
        message(STATUS ">>> No document schemas at '${LUSAN_AREG_SCHEMA_DIR}', the built-in format description is used")
    endif()

    # ADS is a shared library (see conf/cmake/setup.cmake); look for it next to the
    # executable at runtime, and copy it there after each build, the same way the
    # Qt runtime libraries are deployed below.
    set_target_properties(${target} PROPERTIES
        BUILD_RPATH   "$ORIGIN;@loader_path"
        INSTALL_RPATH "$ORIGIN;@loader_path"
    )
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${LUSAN_ADS_TARGET}>" "$<TARGET_FILE_DIR:${target}>"
        COMMENT "Copying ADS shared library next to the executable"
        VERBATIM)
    if (UNIX)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_SONAME_FILE:${LUSAN_ADS_TARGET}>" "$<TARGET_FILE_DIR:${target}>"
            VERBATIM)
    endif()

    set_target_properties(${target} PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER tech.areg.${target}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
        MACOSX_BUNDLE_COPYRIGHT "Copyright (C) ${LUSAN_COPYRIGHT_YEARS} Artak Avetyan (Aregtech)"
        MACOSX_BUNDLE_ICON_FILE lusan.icns
        MACOSX_BUNDLE TRUE
        WIN32_EXECUTABLE TRUE
    )

    if (WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${_qt_bin_dir}/windeployqt.exe"
                --no-opengl-sw
                --no-compiler-runtime
                --no-translations
                --no-system-dxc-compiler
                --no-quick-import
                --no-ffmpeg
                "$<TARGET_FILE:${target}>"
            COMMENT "Deploying Qt runtime libraries for Win32"
        )
    elseif (APPLE)
        # macdeployqt has its own command line, the .app bundle directory must come first
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${_qt_bin_dir}/macdeployqt"
                "$<TARGET_BUNDLE_DIR:${target}>"
                -always-overwrite
            COMMENT "Deploying Qt runtime libraries for macOS"
            VERBATIM
        )
    else()
        message(STATUS "Qt deployment skipped on Linux (handled by system packaging)")
    endif()

    if(QT_VERSION_MAJOR EQUAL 6)
        qt_finalize_executable(${target})
    endif()

    # Linux desktop integration: install the launcher entry and hicolor icons so the app icon
    # shows up in the application menu (the running window's icon comes from QIcon at runtime).
    if (UNIX AND NOT APPLE)
        include(GNUInstallDirs)
        # The installed executable finds the docking library beside it and the Areg libraries
        # in the library folder of the same prefix.
        file(RELATIVE_PATH _lib_rpath "/${CMAKE_INSTALL_BINDIR}" "/${CMAKE_INSTALL_LIBDIR}")
        set_target_properties(${target} PROPERTIES INSTALL_RPATH "$ORIGIN;$ORIGIN/${_lib_rpath}")
        install(TARGETS ${target} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
        install(FILES "$<TARGET_FILE:${LUSAN_ADS_TARGET}>" DESTINATION ${CMAKE_INSTALL_BINDIR})
        install(FILES "$<TARGET_SONAME_FILE:${LUSAN_ADS_TARGET}>" DESTINATION ${CMAKE_INSTALL_BINDIR})
        install(FILES "${LUSAN_BASE}/lusan/res/lusan.init" DESTINATION ${CMAKE_INSTALL_BINDIR}/config)
        install(DIRECTORY "${LUSAN_ROOT}/licenses" DESTINATION ${CMAKE_INSTALL_BINDIR})
        install(FILES "${LUSAN_ROOT}/LICENSE" "${LUSAN_ROOT}/NOTICE" "${_ads_source}" DESTINATION ${CMAKE_INSTALL_BINDIR}/licenses)
        foreach(_license_dir ${LA_LICENSE_DIRS})
            install(DIRECTORY "${_license_dir}" DESTINATION ${CMAKE_INSTALL_BINDIR})
        endforeach()
        if (EXISTS "${LUSAN_AREG_SCHEMA_DIR}")
            install(DIRECTORY "${LUSAN_AREG_SCHEMA_DIR}" DESTINATION ${CMAKE_INSTALL_BINDIR})
        endif()
        install(FILES "${LUSAN_BASE}/lusan/res/logo/lusan-256.png"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps" RENAME lusan.png)
        install(FILES "${LUSAN_BASE}/lusan/res/logo/lusan.svg"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps" RENAME lusan.svg)
        install(FILES "${LUSAN_BASE}/lusan/res/logo/lusan.desktop"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    endif()

endfunction(lusan_add_application)
