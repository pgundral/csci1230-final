#include "raytracer/mesh.h"
#include <iostream>
#include <random>
#include <stdexcept>

static void check(bool passed, const char* message) {
    if (!passed) throw std::runtime_error(message);
}

static void checkBounds() {
    const double infinity = std::numeric_limits<double>::infinity();
    Bounds flat{{-1, -1, 0}, {1, 1, 0}};
    Ray ray({1, 0, 2}, {0, 0, -2}, CoordinateSpace::OBJECT_SPACE);
    check(flat.entry(ray, 1) == 1, "parallel to boundary, grazing flat box");
    check(!std::isfinite(flat.entry(ray, 0.9)), "box beyond interval");
    ray.origin.x = 2;
    check(!std::isfinite(flat.entry(ray, infinity)), "parallel outside slab");
    ray.origin = glm::vec4(0, 0, 0, 1);
    check(flat.entry(ray, infinity) == 0, "inside box");

    BVH tree;
    tree.build(std::vector<Bounds>(9, flat));
    int visits = 0;
    double limit = infinity;
    tree.visit(ray, limit, [&](size_t) { ++visits; return false; });
    check(visits == 9, "coincident centroids");
    tree.build({});
    tree.visit(ray, limit, [&](size_t) { ++visits; return false; });
    check(visits == 9, "rebuilding with empty input");
}

static void checkMesh(const char* filename) {
    auto mesh = std::make_shared<Mesh>(filename);
    PreparedShape linear{}, accelerated{};
    linear.primitive.type = accelerated.primitive.type = PrimitiveType::PRIMITIVE_MESH;
    linear.mesh = std::make_shared<Mesh>(*mesh);
    mesh->buildBVH();
    accelerated.mesh = mesh;

    std::mt19937 random(123);
    std::uniform_real_distribution<float> coord(-1.f, 1.f);
    for (int i = 0; i < 1000; ++i) {
        // Aim at course-mesh surface points from both sides and from varying distances.
        const MeshTriangle& face = mesh->triangles[random() % mesh->triangles.size()];
        glm::vec3 target(0.f);
        for (int k = 0; k < 3; ++k) target += mesh->positions[face.positions[k]] / 3.f;
        glm::vec3 direction{coord(random), coord(random), coord(random)};
        Ray ray(target - direction, direction, CoordinateSpace::OBJECT_SPACE);
        auto reference = ray.intersect(linear);
        auto hit = ray.intersect(accelerated);
        check(reference.object && hit.object, "aimed ray missed mesh");
        check(reference.triangle - linear.mesh->triangles.data() == hit.triangle - mesh->triangles.data(),
              "closest triangle ID");
        check(reference.t == hit.t && reference.barycentric == hit.barycentric, "depth and barycentrics");

        for (float end : {hit.t, std::nextafter(hit.t, std::numeric_limits<float>::infinity())}) {
            bool expected = end > hit.t;
            check((ray.intersect(linear, HitQuery::Any, end).object != nullptr) == expected, "linear light interval");
            check((ray.intersect(accelerated, HitQuery::Any, end).object != nullptr) == expected, "BVH light interval");
        }
    }
}

static void checkOverlappingChildren() {
    // Both children overlap the ray. The first box begins at 1, but its surface is at 10.
    std::vector<Bounds> bounds(4, Bounds{{-1, -1, 1}, {1, 1, 10}});
    bounds.insert(bounds.end(), 4, Bounds{{-1, -1, 2}, {1, 1, 20}});
    BVH tree;
    tree.build(bounds);
    Ray ray({0, 0, 0}, {0, 0, 1}, CoordinateSpace::WORLD_SPACE);
    double limit = 20;
    tree.visit(ray, limit, [&](size_t id) {
        limit = std::min(limit, id < 4 ? 10.0 : 3.0);
        return false;
    });
    check(limit == 3.0, "closest surface in second child");
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    try {
        checkBounds();
        checkOverlappingChildren();
        checkMesh(argv[1]);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
