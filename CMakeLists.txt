cmake_minimum_required(VERSION 3.20)

project(BoneViz VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets OpenGL)
find_package(assimp REQUIRED)

add_executable(boneviz
    src/main.cpp
    src/AnalysisSettingsWidget.h
    src/AnalysisSettingsWidget.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/PlanarSkeletonWidget.h
    src/PlanarSkeletonWidget.cpp
    src/Skeleton.h
    src/Skeleton.cpp
    src/SkeletonAnalysis.h
    src/SkeletonAnalysis.cpp
    src/SkeletonAnalysisConfig.h
    src/SkeletonColors.h
    src/SkeletonColors.cpp
    src/SkeletonDiagnostics.h
    src/SkeletonDiagnostics.cpp
    src/SkeletonImporter.h
    src/SkeletonImporter.cpp
    src/labeling/SkeletonLabeling.h
    src/labeling/SkeletonLabeling.cpp
    src/labeling/SkeletonLabelingAlgorithm.h
    src/labeling/SkeletonLabelingRegistry.h
    src/labeling/SkeletonLabelingRegistry.cpp
    src/labeling/algorithms/DiagnosticSemanticLabelingAlgorithm.h
    src/labeling/algorithms/DiagnosticSemanticLabelingAlgorithm.cpp
    src/labeling/algorithms/NameHeuristicLabelingAlgorithm.h
    src/labeling/algorithms/NameHeuristicLabelingAlgorithm.cpp
    src/labeling/algorithms/NoopLabelingAlgorithm.h
    src/labeling/algorithms/NoopLabelingAlgorithm.cpp
    src/labeling/algorithms/SpatialHeuristicLabelingAlgorithm.h
    src/labeling/algorithms/SpatialHeuristicLabelingAlgorithm.cpp
    src/labeling/algorithms/TopologyHeuristicLabelingAlgorithm.h
    src/labeling/algorithms/TopologyHeuristicLabelingAlgorithm.cpp
    src/SkeletonLegendWidget.h
    src/SkeletonLegendWidget.cpp
    src/SkeletonViewport.h
    src/SkeletonViewport.cpp
    src/SkeletonRenderer.h
    src/SkeletonRenderer.cpp
    src/SkeletonTreeModel.h
    src/SkeletonTreeModel.cpp
)

target_link_libraries(boneviz PRIVATE
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::OpenGL
    assimp::assimp
)

if(MSVC)
    target_compile_options(boneviz PRIVATE /W4)
else()
    target_compile_options(boneviz PRIVATE -Wall -Wextra -Wpedantic)
endif()
