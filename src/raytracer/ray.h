#pragma once
#include <glm/glm.hpp>
#include "utils/scenedata.h"
#include "intersection.h"
#include <limits>

enum class HitQuery { Closest, Any };

// a class for a ray object we can generate
class Ray {
    public:
        Ray(glm::vec3 P, glm::vec3 d, CoordinateSpace s);
        CoordinateSpace space;
        glm::vec4 origin; // point P
        glm::vec4 direction; // direction d

        // calculates P + dt
        glm::vec3 at(float t) {
            return origin + t * direction;
        }

        // generates an obj space ray
        Ray toObjSpace(PreparedShape& object);

        // performs intersections, requires an object space ray
        Intersection intersect(PreparedShape& object, HitQuery query = HitQuery::Closest,
                               double limit = std::numeric_limits<double>::infinity());
    private:
        // helper to solve a quadratic equation
        std::vector<double> solveQuadratic(double a, double b, double c);

        // helpers for each primitive intersection type
        // cube
        Intersection intersectCube(PreparedShape& obj);
        // sphere
        Intersection intersectSphere(PreparedShape& obj);
        Intersection intersectMesh(PreparedShape& obj, HitQuery query, double limit);
        // cylinder
        std::vector<double> intersectInfiniteCylinder();
        std::vector<double> intersectCap(double capHeight);
        Intersection intersectFiniteCylinder(PreparedShape& obj);
        // cone
        std::vector<double> intersectInfiniteCone();
        Intersection intersectFiniteCone(PreparedShape& obj);


};
