#pragma once

#include "utils/scenedata.h"
#include "utils/sceneparser.h"
#include "camera/camera.h"
#include "intersection.h"

// A class representing a scene to be ray-traced

// Feel free to make your own design choices for RayTraceScene, the functions below are all optional / for your convenience.
// You can either implement and use these getters, or make your own design.
// If you decide to make your own design, feel free to delete these as TAs won't rely on them to grade your assignments.

class RayTraceScene
{
public:
    RayTraceScene(int width, int height, const RenderData &metaData);

    // The getter of the width of the scene
    const int& width() const;

    // The getter of the height of the scene
    const int& height() const;

    // The getter of the global data of the scene
    const SceneGlobalData& getGlobalData() const;

    // The getter of the shared pointer to the camera instance of the scene
    const Camera& getCamera() const;

    const std::vector<PreparedShape>& getShapes() const;

    // added support for lights now
    std::vector<SceneLightData> getLights() const;

private:
    std::vector<SceneLightData> m_lights;
    int m_width;
    int m_height;
    std::vector<PreparedShape> m_shapes;
    SceneGlobalData m_globalData;
    Camera m_camera;
};
