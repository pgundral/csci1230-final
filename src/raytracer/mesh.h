#pragma once

#include "bvh.h"
#include <string>
#include <vector>

// OBJ gives positions, normals, and texture coordinates independent indices.
struct MeshTriangle {
    glm::ivec3 positions;
    glm::ivec3 normals = glm::ivec3(-1);
    glm::ivec3 texcoords = glm::ivec3(-1);
    glm::vec3 faceNormal;

    bool hasUVs() const {
        return texcoords.x >= 0 && texcoords.y >= 0 && texcoords.z >= 0;
    }
};

struct Mesh {
    explicit Mesh(const std::string& filename);
    void buildBVH();
    BVH triangleBVH;

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> texcoords;
    std::vector<MeshTriangle> triangles;
};
