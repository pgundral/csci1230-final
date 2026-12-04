#include "sceneparser.h"
#include "scenefilereader.h"
#include <glm/gtx/transform.hpp>

#include <chrono>
#include <iostream>

glm::mat4 SceneParser::composeTransformations(std::vector<SceneTransformation*> transforms){
    auto ctm = glm::mat4(1.f);
    for(SceneTransformation* t : transforms){
        switch(t->type){
        case TransformationType::TRANSFORMATION_TRANSLATE:
            ctm *= glm::translate(t->translate);
            break;
        case TransformationType::TRANSFORMATION_SCALE:
            ctm *= glm::scale(t->scale);
            break;
        case TransformationType::TRANSFORMATION_ROTATE:
            ctm *= glm::rotate(t->angle, t->rotate);
            break;
        case TransformationType::TRANSFORMATION_MATRIX:
            ctm *= t->matrix;
            break;
        };
    }
    return ctm;
}

void SceneParser::dfsHelper(glm::mat4 parent_ctm, SceneNode* current_node, RenderData& renderData){
    // check for base case, where the node ptr is null so there are no children
    if (!current_node){
        return;
    }
    // compose the ctm for this node
    glm::mat4 current_ctm = parent_ctm * composeTransformations(current_node->transformations);

    // append the primitives
    for (ScenePrimitive* p : current_node->primitives){
        auto shape_data = RenderShapeData{
            .primitive = *p,
            .ctm = current_ctm
        };
        renderData.shapes.emplace_back(shape_data);

    }
    // append the lights
    for (SceneLight* l : current_node->lights){
        // default values and metadata
        auto light_data = SceneLightData{
            .id       = l->id,
            .type     = l->type,
            .color    = l->color,
            .function = l->function,
            .pos      = glm::vec4(0.f),
            .dir      = glm::vec4(0.f)
        };
        // if the light is a point or spot, get pos from the ctm
        if (l->type == LightType::LIGHT_POINT ||
            l->type == LightType::LIGHT_SPOT) {
            // we transform from the ORIGIN (node's space) to the WORLD SPACE using the CTM
            // NOTE: w=1 b/c this is a point
            light_data.pos = current_ctm * glm::vec4(0.f, 0.f, 0.f, 1.f);
        }
        // if the light is directional or spot, we need direction
        // we transform the light's stored direction vector with the ctm
        if (l->type == LightType::LIGHT_DIRECTIONAL ||
            l->type == LightType::LIGHT_SPOT) {
            // stored dir vector (w=0) is translated to WORLD SPACE
            light_data.dir =
                current_ctm * glm::vec4(glm::vec3(l->dir), 0.f);
        }
        // if the light is a spot, we need the angle and penumbra
        if (l->type == LightType::LIGHT_SPOT) {
            light_data.penumbra = l->penumbra;
            light_data.angle = l->angle;
        }
        // push to lights vector
        renderData.lights.emplace_back(light_data);
    }
    // recursion: we call the DFS calculations on each child of this node until
    // there are none, i.e. the child pointer passed is null/doesn't exist
    for (SceneNode* child : current_node->children){
        // we call our helper and pass:
        // our current accumulated ctm DOWN as the "parent's ctm"
        // a pointer to the child
        // a reference to our renderData that we are constructing
        dfsHelper(current_ctm, child, renderData);
    }
}

bool SceneParser::parse(std::string filepath, RenderData &renderData) {
    ScenefileReader fileReader = ScenefileReader(filepath);
    bool success = fileReader.readJSON();
    if (!success) {
        return false;
    }

    // TODO: Use your Lab 5 code here
    renderData.globalData = fileReader.getGlobalData();
    renderData.cameraData = fileReader.getCameraData();
    // get ptr to root node
    SceneNode* root = fileReader.getRootNode();
    // clear shapes and lights lists
    renderData.shapes.clear();
    renderData.lights.clear();
    // call the helper which implements DFS:
    // start with the root node and the untransformed/identity matrix
    dfsHelper(glm::mat4(1.f), root, renderData);

    return true;
}
