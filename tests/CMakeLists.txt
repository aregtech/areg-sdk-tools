# ---------------------------------------------------------------------------
# Lusan tests (opt-in: -DLUSAN_BUILD_TESTS=ON).
#
# The Lusan sources are compiled once, into the core library of the application. Each test
# compiles its own driver and links that library, so a test never lists application sources.
#
# Every test carries one label:
#   unit    documents, models and rules, no window; seconds for the whole group
#   ui      real widgets and windows on the offscreen platform
#   slow    long sweeps, screenshots and the responsiveness measurements
#
#   ctest --test-dir build -L unit -j 8     while working on a change
#   ctest --test-dir build -LE slow -j 8    before handing a change over
#   ctest --test-dir build -j 8             everything, before a merge
# ---------------------------------------------------------------------------

# The tests that drive real widgets run on the offscreen platform. windeployqt installs the
# plugins the application itself needs and the offscreen one is not among them, so without this
# copy those tests abort before main behind a modal dialog that names no test. The copy belongs
# here rather than beside the application, because it is a prerequisite of these tests and has to
# travel with them into any project that builds them.
#
# Copied while configuring rather than after a build: windeployqt resets the plugin directory
# whenever it runs, and a step tied to the application target does not run when only the test
# targets are rebuilt.
if (WIN32)
    if (CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(LUSAN_OFFSCREEN_PLUGIN "qoffscreend.dll")
    else()
        set(LUSAN_OFFSCREEN_PLUGIN "qoffscreen.dll")
    endif()

    set(LUSAN_QT_PLUGIN_SOURCE "${_qt_bin_dir}/../plugins/platforms/${LUSAN_OFFSCREEN_PLUGIN}")
    if (EXISTS "${LUSAN_QT_PLUGIN_SOURCE}")
        file(COPY "${LUSAN_QT_PLUGIN_SOURCE}"
             DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/platforms")
        message(STATUS "LUSAN: >>> ${LUSAN_OFFSCREEN_PLUGIN} placed beside the executable for the widget tests")
    else()
        message(WARNING "LUSAN: ${LUSAN_QT_PLUGIN_SOURCE} was not found. The widget tests abort "
                        "before main until it is placed beside the executable.")
    endif()
endif()

enable_testing()

set(LUSAN_TEST_DATA "${LUSAN_ROOT}/tests/data")

# ###########################################################################
# function ...: lusan_add_test_program
# usage ......: lusan_add_test_program(<target> <source> ...)
# ###########################################################################
#
# \brief    Creates a console test program from the given sources, linked with the Lusan core
#           library and the compiled-in resources.
#
function(lusan_add_test_program target)

    qt_add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE ${LUSAN_ROOT})
    target_compile_definitions(${target} PRIVATE LUSAN_TEST_DATA_DIR="${LUSAN_TEST_DATA}")
    target_link_libraries(${target} PRIVATE ${LUSAN_CORE_TARGET} ${LUSAN_RESOURCES_TARGET})
    set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE OFF)

endfunction(lusan_add_test_program)

# ###########################################################################
# function ...: lusan_add_test
# usage ......: lusan_add_test(<name> TARGET <target> LABEL <unit|ui|slow> SOURCE <file>
#                              [ARGS ...])
# ###########################################################################
#
# \brief    Creates a test program and registers it with ctest, on the offscreen platform.
# \param    name            The ctest name.
# \param    TARGET          The name of the executable target.
# \param    LABEL           The group the test belongs to.
# \param    SOURCE          The test driver, relative to the `tests` folder.
# \param    ARGS            Arguments of the test program.
#
function(lusan_add_test name)

    cmake_parse_arguments(LT "" "TARGET;LABEL;SOURCE" "ARGS" ${ARGN})

    lusan_add_test_program(${LT_TARGET} "${LUSAN_ROOT}/tests/${LT_SOURCE}")
    add_test(NAME ${name} COMMAND ${LT_TARGET} ${LT_ARGS})
    set_tests_properties(${name} PROPERTIES
        LABELS      "${LT_LABEL}"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

endfunction(lusan_add_test)

# ---------------------------------------------------------------------------
# Documents, models and rules
# ---------------------------------------------------------------------------

# The state machine document model.
lusan_add_test(sm_model_tests TARGET lusan_sm_tests LABEL unit SOURCE sm/SMModelTests.cpp)

# The reference walker.
lusan_add_test(sm_reference_tests TARGET lusan_sm_reference_tests LABEL unit SOURCE sm/SMReferenceTests.cpp)

# Deterministic XML round trip and robustness of the parser.
lusan_add_test(sm_serialization_tests TARGET lusan_sm_serialization_tests LABEL unit SOURCE sm/SMSerializationTests.cpp)

# The structural and reference validation, including the sweep over the reference documents.
lusan_add_test(sm_validation_tests TARGET lusan_sm_validation_tests LABEL unit SOURCE sm/SMValidationTests.cpp)

# The undo and redo commands of the state machine and the service interface.
lusan_add_test(sm_command_tests TARGET lusan_sm_command_tests LABEL unit SOURCE sm/SMCommandTests.cpp)
lusan_add_test(si_command_tests TARGET lusan_si_command_tests LABEL unit SOURCE si/SICommandTests.cpp)

# The guard tree: parser, rendering, code preview and commands.
lusan_add_test(sm_guard_tests TARGET lusan_sm_guard_tests LABEL unit SOURCE sm/SMGuardTests.cpp)

# The steps between the guard grid and the guard tree, type ranking and where-used.
lusan_add_test(sm_guard_ladder_tests TARGET lusan_sm_guard_ladder_tests LABEL unit SOURCE sm/SMGuardLadderTests.cpp)

# The symbol catalog of the guard editor and the search for the nearest name.
lusan_add_test(sm_guard_catalog_tests TARGET lusan_sm_guard_catalog_tests LABEL unit SOURCE sm/SMGuardCatalogTests.cpp)

# The guard evaluator behind the Try-it strip.
lusan_add_test(sm_guard_eval_tests TARGET lusan_sm_guard_eval_tests LABEL unit SOURCE sm/SMGuardEvalTests.cpp)

# Symbol assistance for verbatim code.
lusan_add_test(sm_symbol_tests TARGET lusan_sm_symbol_tests LABEL unit SOURCE sm/SMSymbolIndexTests.cpp)

# The data type document: the file format, the name that follows the file and the validation.
lusan_add_test(dt_document_tests TARGET lusan_dt_document_tests LABEL unit SOURCE dt/DTDocumentTests.cpp)

# A service interface reading types out of an included data type document.
lusan_add_test(dt_import_tests TARGET lusan_dt_import_tests LABEL unit SOURCE dt/DTImportTests.cpp)

# The element table each document format is validated against.
lusan_add_test(doc_schema_tests TARGET lusan_doc_schema_tests LABEL unit SOURCE common/DocSchemaTests.cpp)

# The log models on synthetic entries, so neither a collector nor an archive is needed.
lusan_add_test(log_model_tests TARGET lusan_log_model_tests LABEL unit SOURCE log/LogModelTests.cpp)

# ---------------------------------------------------------------------------
# Widgets and windows
# ---------------------------------------------------------------------------

# An icon follows the theme after a control took it, and a time is written in the configured unit.
lusan_add_test(theme_icon_tests TARGET lusan_theme_icon_tests LABEL ui SOURCE common/ThemeIconTests.cpp)

# The argument mapping table over the argument list of an action call.
lusan_add_test(sm_mapping_tests TARGET lusan_sm_mapping_tests LABEL ui SOURCE sm/SMArgMapTableTests.cpp)

# The operations editor: the stored edits, the status line, the marked rows and the gestures.
lusan_add_test(sm_operations_editor_tests TARGET lusan_sm_operations_editor_tests LABEL ui SOURCE sm/SMOperationsEditorTests.cpp)

# The modified mark follows the first keystroke, and after a save the distance to the saved state.
lusan_add_test(sm_dirty_mark TARGET lusan_sm_dirty_mark LABEL ui SOURCE sm/SMDirtyMarkTests.cpp
               ARGS ${LUSAN_TEST_DATA}/TrafficLight.fsml ${CMAKE_CURRENT_BINARY_DIR}/dirty-mark)

# The canvas draws the transitions of the document and nothing else. Most transitions of this
# document carry no stored route, so the automatic routing is checked too.
lusan_add_test(sm_edge_parity TARGET lusan_sm_edge_parity LABEL ui SOURCE sm/SMEdgeParityTests.cpp
               ARGS ${LUSAN_TEST_DATA}/FullFeature.fsml ${CMAKE_CURRENT_BINARY_DIR}/edge-parity-shots)

# The shared editor pages over both document kinds, with a picture of each page.
lusan_add_test(design_pages TARGET lusan_design_pages LABEL ui SOURCE common/DesignPageTests.cpp
               ARGS ${LUSAN_TEST_DATA}/TrafficLight.fsml ${CMAKE_CURRENT_BINARY_DIR}/design-pages)

# The log controls judged on what they paint, with a picture of each.
lusan_add_test(log_ui_tests TARGET lusan_log_ui_tests LABEL ui SOURCE log/LogUiTests.cpp
               ARGS ${CMAKE_CURRENT_BINARY_DIR}/log-shots)

# The lines an extension draws under a log row: row height, painting, mouse and tooltip.
lusan_add_test(log_row_lines_tests TARGET lusan_log_row_lines_tests LABEL ui SOURCE log/LogRowLinesTests.cpp)

# The columns an extension adds to the log tables: ids, names, place, cells, painting and mouse.
lusan_add_test(log_column_tests TARGET lusan_log_column_tests LABEL ui SOURCE log/LogColumnTests.cpp)

# The values the log column filters offer, and the time a filter change takes.
lusan_add_test(log_filter_tests TARGET lusan_log_filter_tests LABEL ui SOURCE log/LogFilterTests.cpp)

# The priorities picked in the offline scope panel and the logs shown for them.
lusan_add_test(offline_scopes_tests TARGET lusan_offline_scopes_tests LABEL ui SOURCE log/OfflineScopesTests.cpp)

# The lists of the editor pages sorted by a click on the header.
lusan_add_test(list_sort_tests TARGET lusan_list_sort_tests LABEL ui SOURCE common/ListSortTests.cpp)

# The guarantees the main window gives its document and log windows.
lusan_add_test(mdi_window_tests TARGET lusan_mdi_window_tests LABEL ui SOURCE common/MdiWindowTests.cpp)

# The extension registry and the anchors of the main window.
lusan_add_test(extension_tests TARGET lusan_extension_tests LABEL ui SOURCE common/ExtensionTests.cpp)

# The workspace tree and the open documents follow the files changed on disk.
lusan_add_test(workspace_watch_tests TARGET lusan_workspace_watch_tests LABEL ui SOURCE common/WorkspaceWatchTests.cpp)

# ---------------------------------------------------------------------------
# Long runs
# ---------------------------------------------------------------------------

# The design canvas driven by synthetic mouse and key events.
lusan_add_test(sm_canvas_tests TARGET lusan_sm_canvas_tests LABEL slow SOURCE sm/SMCanvasSmokeTests.cpp
               ARGS ${LUSAN_TEST_DATA}/TrafficLight.fsml ${CMAKE_CURRENT_BINARY_DIR}/canvas-shots)

# The guard bar and the Methods page, with pictures.
lusan_add_test(sm_guard_ui_shots TARGET lusan_sm_guard_ui_shots LABEL slow SOURCE sm/SMGuardUiShots.cpp
               ARGS ${LUSAN_TEST_DATA}/GuardDemo.fsml ${CMAKE_CURRENT_BINARY_DIR}/guard-shots)

# The guard editor from the widgets to the saved file, in the light and the dark theme.
lusan_add_test(sm_guard_sweep TARGET lusan_sm_guard_sweep LABEL slow SOURCE sm/SMGuardSweep.cpp
               ARGS ${LUSAN_TEST_DATA}/GuardDemo.fsml ${CMAKE_CURRENT_BINARY_DIR}/guard-sweep)

# The log windows with the parts they must carry, and a picture of each.
lusan_add_test(log_window_shots TARGET lusan_log_window_shots LABEL slow SOURCE log/LogWindowShots.cpp
               ARGS ${CMAKE_CURRENT_BINARY_DIR}/log-window-shots)

# The time of the frequent interactions on a large generated document.
lusan_add_test(sm_perf TARGET lusan_sm_perf LABEL slow SOURCE sm/SMPerformanceTests.cpp
               ARGS ${CMAKE_CURRENT_BINARY_DIR}/perf)

# These measure or wait for elapsed time, so nothing else runs beside them.
set_tests_properties(sm_perf mdi_window_tests workspace_watch_tests PROPERTIES RUN_SERIAL TRUE)

# Edits an internal transition through the Internal tab, saves, reloads and takes pictures.
# Not registered with ctest: it is run by hand on a real display, so the pictures carry text.
#   lusan_sm_internal_transition_shots <TrafficLight.fsml> <output directory>
lusan_add_test_program(lusan_sm_internal_transition_shots
    "${LUSAN_ROOT}/tests/sm/SMInternalTransitionShots.cpp")

# Saves the pictures of the application for the documents. Not registered with ctest: it is run
# by hand on a real display.
#   lusan_document_pictures <Areg SDK examples> <log archive> <output directory>
lusan_add_test_program(lusan_document_pictures
    "${LUSAN_ROOT}/tests/common/DocumentPictures.cpp")
