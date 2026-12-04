#pragma once

#include <glm/glm.hpp>
#include <utils/scenedata.h>
#include "raytracer/ray.h"

// A class representing a virtual camera.

// Feel free to make your own design choices for Camera class, the functions below are all optional / for your convenience.
// You can either implement and use these getters, or make your own design.
// If you decide to make your own design, feel free to delete these as TAs won't rely on them to grade your assignments.

class Camera {
public:
    // this is the constructor
    // we need to copy values from the SceneCameraData into this camera to output the matrices below
    Camera(const SceneCameraData& data, int width, int height);

    // transform a camera space ray into world space
    void toWorldSpace(Ray& ray);

    // Returns the view matrix for the current camera settings.
    // You might also want to define another function that return the inverse of the view matrix.
    glm::mat4 getViewMatrix() const;
    glm::mat4 getCameraToWorld() const;

    // Returns the aspect ratio of the camera.
    float getAspectRatio() const;

    // Returns the height angle of the camera in RADIANS.
    float getHeightAngle() const;

    // Returns the focal length of this camera.
    // This is for the depth of field extra-credit feature only;
    // You can ignore if you are not attempting to implement depth of field.
    float getFocalLength() const;

    // Returns the focal length of this camera.
    // This is for the depth of field extra-credit feature only;
    // You can ignore if you are not attempting to implement depth of field.
    float getAperture() const;

    // image dimensions
    int m_width;
    int m_height;

    // view plane dimensions
    float viewHeight;
    float viewWidth;

private:
    // position
    glm::vec3 m_position;

    // values copied from SceneCameraData
    float m_aspectRatio;
    float m_heightAngle;
    float m_focalLength;
    float m_aperture;

    // transformation matrices!
    glm::mat4 m_cameraToWorld;
    glm::mat4 m_viewMatrix;

    // store SceneCameraData in case we want to access it's attributes later
    SceneCameraData m_cameraData;

};
