cmake_minimum_required(VERSION 3.16)

# Sets project name
project(final_project LANGUAGES CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Sets C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Specifies required Qt components
find_package(Qt6 REQUIRED COMPONENTS Concurrent)
find_package(Qt6 REQUIRED COMPONENTS Core)
find_package(Qt6 REQUIRED COMPONENTS Gui)
find_package(Qt6 REQUIRED COMPONENTS Xml)
find_package(OpenEXR 3 CONFIG REQUIRED)

# Allows you to include files from within those directories, without prefixing their filepaths
include_directories(src)

add_definitions(-DGLM_FORCE_SWIZZLE)

# Specifies .cpp and .h files to be passed to the compiler
add_executable(${PROJECT_NAME}
  src/main.cpp
  src/modeling/lsystem.h src/modeling/lsystem.cpp
  
  src/camera/camera.cpp
  src/raytracer/raytracer.cpp
  src/raytracer/raytracescene.cpp
  src/utils/scenefilereader.cpp
  src/utils/sceneparser.cpp

  src/camera/camera.h
  src/raytracer/raytracer.h
  src/raytracer/raytracescene.h
  src/utils/rgba.h
  src/utils/mippalette.h
  src/utils/scenedata.h
  src/utils/scenefilereader.h
  src/utils/sceneparser.h

  src/utils/imagereader.h src/utils/imagereader.cpp
  src/utils/ini_utils.h src/utils/ini_utils.cpp
  src/raytracer/ray.h
  src/raytracer/intersection.h
  src/raytracer/intersection.cpp
  src/raytracer/texturemapper.h
  src/raytracer/texturemapper.cpp
  src/raytracer/imagefilter.h
  src/raytracer/imagefilter.cpp
  src/raytracer/environmentmap.h src/raytracer/environmentmap.cpp
  src/raytracer/lighting.h
  src/raytracer/lighting.cpp
  src/raytracer/ray.cpp
  src/raytracer/mesh.h
  src/raytracer/mesh.cpp
  src/raytracer/bvh.h src/raytracer/bvh.cpp
  src/raytracer/tracestats.h

)

option(RAYTRACE_STATS "Count ray and intersection tests during rendering" OFF)
if (RAYTRACE_STATS)
  target_compile_definitions(${PROJECT_NAME} PRIVATE RAYTRACE_STATS)
endif()

# GLM: this creates its library and allows you to `#include "glm/..."`
add_subdirectory(glm)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt::Concurrent
    Qt::Core
    Qt::Gui
    Qt::Xml
    OpenEXR::OpenEXR
)

# Set this flag to silence warnings on Windows
if (MSVC OR MSYS OR MINGW)
  set(CMAKE_CXX_FLAGS "-Wno-volatile")
endif()

# Set this flag to silence warnings on MacOS
if (APPLE)
  set(CMAKE_CXX_FLAGS "-Wno-deprecated-volatile")
endif()

option(BUILD_TESTING "Build raytracer regression tests" OFF)
if (BUILD_TESTING)
  enable_testing()
  add_executable(test_acceleration
    tests/acceleration.cpp
    src/raytracer/bvh.cpp
    src/raytracer/mesh.cpp
    src/raytracer/ray.cpp
  )
  add_test(NAME acceleration COMMAND test_acceleration
    "${CMAKE_CURRENT_SOURCE_DIR}/scenefiles/intersect/meshes/bunny.obj")
endif()
