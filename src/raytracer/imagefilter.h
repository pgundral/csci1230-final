#pragma once
#include <QImage>
// class to set up filtering
class ImageFilter {
public:
    QImage downsample(QImage& source, float scaleX, float scaleY);
    QImage resize(QImage& source, int width, int height);

private:
    float triangleWeight(float distance, float radius);
};
