cmake_minimum_required(VERSION 3.20)
project(BoneViz VERSION 0.2.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
option(BONEVIZ_BUILD_GUI "Build the Qt desktop application" ON)
include(CTest)
find_package(Qt6 REQUIRED COMPONENTS Core Gui)
find_package(assimp REQUIRED)

add_library(boneviz_core
    src/Skeleton.cpp
    src/SkeletonAnalysis.cpp
    src/SkeletonDiagnostics.cpp
    src/labeling/SkeletonLabeling.cpp
    src/labeling/SkeletonLabelingRegistry.cpp
    src/labeling/algorithms/DiagnosticSemanticLabelingAlgorithm.cpp
    src/labeling/algorithms/NameHeuristicLabelingAlgorithm.cpp
    src/labeling/algorithms/NoopLabelingAlgorithm.cpp
    src/labeling/algorithms/SpatialHeuristicLabelingAlgorithm.cpp
    src/labeling/algorithms/TopologyHeuristicLabelingAlgorithm.cpp
)
target_include_directories(boneviz_core PUBLIC src)
target_link_libraries(boneviz_core PUBLIC Qt6::Core Qt6::Gui)
add_library(boneviz_io src/SkeletonImporter.cpp src/LabelingProject.cpp)
target_link_libraries(boneviz_io PUBLIC boneviz_core PRIVATE assimp::assimp)

# Record the actual source snapshot, including uncommitted changes, in reports.
execute_process(COMMAND git rev-parse HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE BONEVIZ_REV OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT BONEVIZ_REV)
    set(BONEVIZ_REV "unknown")
endif()
file(GLOB_RECURSE BONEVIZ_SOURCES CONFIGURE_DEPENDS "src/*.cpp" "src/*.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${BONEVIZ_SOURCES})
set(BONEVIZ_HASHES "")
foreach(source ${BONEVIZ_SOURCES})
    file(SHA256 ${source} source_hash)
    string(APPEND BONEVIZ_HASHES "${source_hash}")
endforeach()
string(SHA256 BONEVIZ_TREE_HASH "${BONEVIZ_HASHES}")
add_executable(boneviz_report src/cli/main.cpp)
target_link_libraries(boneviz_report PRIVATE boneviz_io)
target_compile_definitions(boneviz_report PRIVATE
    BONEVIZ_SOURCE_REVISION="${BONEVIZ_REV}"
    BONEVIZ_SOURCE_TREE_SHA256="${BONEVIZ_TREE_HASH}")

if(BONEVIZ_BUILD_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets OpenGL)
    add_library(boneviz_ui
        src/AnalysisSettingsWidget.cpp
        src/MainWindow.cpp
        src/MainWindowUi.cpp
        src/PlanarSkeletonWidget.cpp
        src/SkeletonColors.cpp
        src/SkeletonLegendWidget.cpp
        src/SkeletonViewport.cpp
        src/SkeletonRenderer.cpp
        src/SkeletonTreeModel.cpp
    )
    target_link_libraries(boneviz_ui PUBLIC boneviz_io Qt6::Widgets Qt6::OpenGLWidgets Qt6::OpenGL)
    add_executable(boneviz src/main.cpp)
    target_link_libraries(boneviz PRIVATE boneviz_ui)
    if(BUILD_TESTING)
        add_executable(test_ui tests/test_ui.cpp)
        target_link_libraries(test_ui PRIVATE boneviz_ui)
        find_program(XVFB_RUN xvfb-run)
        if(XVFB_RUN)
            add_test(NAME ui_workflow COMMAND ${XVFB_RUN} -a $<TARGET_FILE:test_ui>)
            set_tests_properties(ui_workflow PROPERTIES TIMEOUT 30)
        endif()
    endif()
endif()

if(BUILD_TESTING)
    add_executable(test_sampling tests/test_sampling.cpp)
    target_link_libraries(test_sampling PRIVATE boneviz_core)
    add_test(NAME sampling COMMAND test_sampling)
    add_executable(test_project tests/test_project.cpp)
    target_link_libraries(test_project PRIVATE boneviz_io)
    add_test(NAME project_roundtrip COMMAND test_project)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME cli_report COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli.py $<TARGET_FILE:boneviz_report>)
    endif()
endif()

foreach(target boneviz_core boneviz_io)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
