#pragma once

#include "ray.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

struct Bounds {
    glm::dvec3 low{std::numeric_limits<double>::infinity()};
    glm::dvec3 high{-std::numeric_limits<double>::infinity()};

    void include(glm::dvec3 point);
    Bounds toWorld(const glm::mat4& transform) const;
    double entry(const Ray& ray, double limit) const;
};

// Leaves hold original shape or triangle indices. The geometry stays in scene order.
class BVH {
public:
    void build(const std::vector<Bounds>& bounds);
    bool empty() const { return nodes.empty(); }
    const Bounds& bounds() const { return nodes.front().bounds; }

    // A visitor may shorten limit after a closer hit, or return true to stop a shadow ray.
    template<class Visitor>
    bool visit(const Ray& ray, double& limit, Visitor visitItem) const {
        if (empty() || !std::isfinite(bounds().entry(ray, limit))) return false;
        return visitNode(0, ray, limit, visitItem);
    }

private:
    struct Node {
        Bounds bounds;
        size_t first = 0, count = 0;
        size_t left = 0, right = 0;
    };
    std::vector<Node> nodes;
    std::vector<size_t> items;
    size_t buildNode(const std::vector<Bounds>& bounds, size_t first, size_t end);

    template<class Visitor>
    bool visitNode(size_t index, const Ray& ray, double& limit, Visitor& visitItem) const {
        const Node& node = nodes[index];
        if (node.count) {
            for (size_t i = node.first; i < node.first + node.count; ++i) {
                if (visitItem(items[i])) return true;
            }
            return false;
        }
        size_t nearChild = node.left, farChild = node.right;
        double nearT = nodes[nearChild].bounds.entry(ray, limit);
        double farT = nodes[farChild].bounds.entry(ray, limit);
        if (nearT > farT) {
            std::swap(nearT, farT);
            std::swap(nearChild, farChild);
        }
        if (!std::isfinite(nearT)) return false;
        if (visitNode(nearChild, ray, limit, visitItem)) return true;
        // The nearer child's triangles may have tightened the search interval.
        return std::isfinite(farT) && farT <= limit && visitNode(farChild, ray, limit, visitItem);
    }
};
