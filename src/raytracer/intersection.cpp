#include "intersection.h"
#include "mesh.h"
#include "utils/scenedata.h"
#include "ray.h"
#include <math.h>

void Intersection::generateNormal(){
    // check primitive type and set normal using appropriate helper
    switch (object->primitive.type) {
        case PrimitiveType::PRIMITIVE_CUBE:
            normal = cubeNormal();
            break;
        case PrimitiveType::PRIMITIVE_SPHERE:
            normal = sphereNormal();
            break;
        case PrimitiveType::PRIMITIVE_CYLINDER:
            normal = cylinderNormal();
            break;
        case PrimitiveType::PRIMITIVE_CONE:
            normal = coneNormal();
            break;
        case PrimitiveType::PRIMITIVE_MESH:
            normal = meshNormal();
            break;
        }
}

Normal Intersection::meshNormal() {
    Normal face{CoordinateSpace::OBJECT_SPACE, triangle->faceNormal};
    glm::vec3 smooth(0.f);
    for (int i = 0; i < 3; ++i) {
        int index = triangle->normals[i];
        if (index < 0) return face;
        const glm::vec3& n = object->mesh->normals[index];
        if (n == glm::vec3(0.f)) return face;
        smooth += barycentric[i] * n;
    }
    if (glm::dot(smooth, smooth) == 0.f) return face;
    return {CoordinateSpace::OBJECT_SPACE, smooth};
}

Normal Intersection::cubeNormal(){
    Normal result{};
    result.space = CoordinateSpace::OBJECT_SPACE;
    // use the stored CubeFace information to get the normal
    result.coords = glm::vec3(0);
    result.coords[cubeFace.axis] = cubeFace.face*2;

    return result;
}
Normal Intersection::sphereNormal(){
    return Normal{
        .space = CoordinateSpace::OBJECT_SPACE,
        .coords = 2.f*pos
    };
}
Normal Intersection::cylinderNormal(){
    Normal result{};
    result.space = CoordinateSpace::OBJECT_SPACE;
    result.coords = glm::vec3(0);

    // check the cap first
    if (std::abs(capFace) > 0.f){
        result.coords[1] = capFace*2;
    }
    else {
        result.coords = glm::vec3(pos.x, 0, pos.z);
    }

    return result;
}
Normal Intersection::coneNormal(){
    Normal result{};
    result.space = CoordinateSpace::OBJECT_SPACE;

    // check the cap first
    if (capFace == -0.5f){
        result.coords = glm::vec3(0, -1, 0);
    }
    else {
        // general formula for the gradient
        result.coords = glm::vec3(
            2.0f * pos.x,
            0.25f - 0.5f * pos.y,
            2.0f * pos.z
        );

        // EDGE CASE: at the exact tip, the gradient is 0 vector, so we have to set it explicitly
        if (result.coords == glm::vec3(0.0f)) {
            result.coords = glm::vec3(0, 1, 0);
        }
    }

    return result;
}

// function to transform the normal to world space using PreparedShape's stored normalToWorld matrix
void Intersection::normalToWorld(){
    normal.space = CoordinateSpace::WORLD_SPACE;
    normal.coords = object->normalToWorld * normal.coords;
}

// function to transform the Intersection's coordinates to world space the given Ray's world space P and d
void Intersection::positionToWorld(Ray& ray){
    // sanity check
    if (ray.space == CoordinateSpace::WORLD_SPACE){
        pos = ray.at(t);
        space = CoordinateSpace::WORLD_SPACE;
    }
}
