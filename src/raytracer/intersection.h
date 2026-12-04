#pragma once

#include "utils/scenedata.h"

class Ray;
struct MeshTriangle;

// struct for storing the normal along with it's space
struct Normal{
    CoordinateSpace space;
    glm::vec3 coords;
};

struct CubeFace{
    int axis;
    float face;
};

// a hit in local object space
class Intersection {
    public:
        CoordinateSpace space;
        float t;
        glm::vec3 pos;
        PreparedShape* object;
        // empty unless chosen for lighting calculations
        Normal normal;
        // in the case of a cube, for the normal, store the face/axis it is on
        CubeFace cubeFace;
        // in the case of a cap, for the normal, store the 0.5/-0.5 associated with it
        float capFace = 0.f;
        const MeshTriangle* triangle = nullptr;
        glm::vec3 barycentric = glm::vec3(0.f);

        // functions for generating the normal based on the shape type
        void generateNormal();
        Normal cubeNormal();
        Normal sphereNormal();
        Normal cylinderNormal();
        Normal coneNormal();
        Normal meshNormal();

        // function to transform the normal to world space using PreparedShape's stored normalToWorld matrix
        void normalToWorld();

        // function to transform the Intersection's coordinates to world space the given Ray's world space P and d
        void positionToWorld(Ray& ray);
};



