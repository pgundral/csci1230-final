#include "raytracescene.h"
#include "utils/sceneparser.h"

RayTraceScene::RayTraceScene(int width, int height, const RenderData &metaData) :
    m_width(width),
    m_height(height),
    m_globalData(metaData.globalData),
    m_camera(metaData.cameraData, width, height){
    // Optional TODO: implement this. Store whatever you feel is necessary.
    m_lights = metaData.lights;
    m_shapes.reserve(metaData.shapes.size());
    for (const RenderShapeData &shape : metaData.shapes){
        // prepare a vector of shapes to now include CTM, CTM^-1, and NORM
        m_shapes.emplace_back(
            PreparedShape{
                .primitive = shape.primitive,
                .objectToWorld = shape.ctm,
                .worldToObject = glm::inverse(shape.ctm),
                .normalToWorld = glm::inverse(glm::transpose(shape.ctm))
            }
            );
    };
}

const int& RayTraceScene::width() const {
    // Optional TODO: implement the getter or make your own design
    // throw std::runtime_error("not implemented");
    return m_width;
}

const int& RayTraceScene::height() const {
    // Optional TODO: implement the getter or make your own design
    // throw std::runtime_error("not implemented");
    return m_height;
}

const SceneGlobalData& RayTraceScene::getGlobalData() const {
    // Optional TODO: implement the getter or make your own design
    // throw std::runtime_error("not implemented");
    return m_globalData;
}

const Camera& RayTraceScene::getCamera() const {
    // Optional TODO: implement the getter or make your own design
    // throw std::runtime_error("not implemented");
    return m_camera;
}

const std::vector<PreparedShape>& RayTraceScene::getShapes() const {
    return m_shapes;
}

std::vector<SceneLightData> RayTraceScene::getLights() const {
    return m_lights;
}
