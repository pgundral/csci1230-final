#include "bvh.h"
#include "tracestats.h"
#include <numeric>

void Bounds::include(glm::dvec3 point) {
    low = glm::min(low, point);
    high = glm::max(high, point);
}

Bounds Bounds::toWorld(const glm::mat4& transform) const {
    Bounds world;
    glm::dmat4 matrix(transform);
    for (int corner = 0; corner < 8; ++corner) {
        glm::dvec4 point(corner & 1 ? high.x : low.x, corner & 2 ? high.y : low.y,
                         corner & 4 ? high.z : low.z, 1.0);
        world.include(glm::dvec3(matrix * point));
    }
    // Leave room for roundoff when the primitive routine transforms the ray in float.
    glm::dvec3 magnitude = glm::max(glm::abs(world.low), glm::abs(world.high));
    glm::dvec3 padding = 8.0 * std::numeric_limits<float>::epsilon() * glm::max(magnitude, glm::dvec3(1));
    world.low -= padding;
    world.high += padding;
    return world;
}

double Bounds::entry(const Ray& ray, double limit) const {
    countTrace(stats.boxes);
    constexpr double miss = std::numeric_limits<double>::infinity();
    double enter = 0.0;
    for (int i = 0; i < 3; ++i) {
        double origin = ray.origin[i], direction = ray.direction[i];
        if (direction == 0.0) {
            if (origin < low[i] || origin > high[i]) return miss;
            continue;
        }
        double a = (low[i] - origin) / direction;
        double b = (high[i] - origin) / direction;
        if (a > b) std::swap(a, b);
        enter = std::max(enter, a);
        limit = std::min(limit, b);
        if (enter > limit) return miss;
    }
    return enter;
}

void BVH::build(const std::vector<Bounds>& bounds) {
    nodes.clear();
    items.resize(bounds.size());
    std::iota(items.begin(), items.end(), size_t{0});
    if (!items.empty()) buildNode(bounds, 0, items.size());
}

size_t BVH::buildNode(const std::vector<Bounds>& bounds, size_t first, size_t end) {
    size_t index = nodes.size();
    nodes.emplace_back();
    Bounds centroids;
    for (size_t i = first; i < end; ++i) {
        const Bounds& item = bounds[items[i]];
        nodes[index].bounds.include(item.low);
        nodes[index].bounds.include(item.high);
        centroids.include(0.5 * (item.low + item.high));
    }
    glm::dvec3 extent = centroids.high - centroids.low;
    int axis = extent.y > extent.x ? 1 : 0;
    if (extent.z > extent[axis]) axis = 2;
    if (end - first <= 4 || extent[axis] == 0.0) {
        nodes[index].first = first;
        nodes[index].count = end - first;
        return index;
    }
    size_t middle = first + (end - first) / 2;
    std::nth_element(items.begin() + first, items.begin() + middle, items.begin() + end,
        [&](size_t a, size_t b) {
            return bounds[a].low[axis] + bounds[a].high[axis] < bounds[b].low[axis] + bounds[b].high[axis];
        });
    // Building a child may reallocate nodes. Keep indices across recursive calls.
    nodes[index].left = buildNode(bounds, first, middle);
    nodes[index].right = buildNode(bounds, middle, end);
    return index;
}
