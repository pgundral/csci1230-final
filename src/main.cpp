#include "modeling/lsystem.h"
#include <QTemporaryDir>
#include <optional>
#include <cmath>
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QImage>
#include <QtCore>

#include <iostream>
#include <stdexcept>
#include "utils/ini_utils.h"
#include "utils/sceneparser.h"
#include "raytracer/raytracer.h"
#include "raytracer/raytracescene.h"

static LSystem::Config readTreeConfig(const QSettings& settings) {
    LSystem::Config c;
    auto integer = [&](QString key, int fallback, int low, int high) {
        bool ok;
        int n = settings.value("Tree/" + key, fallback).toInt(&ok);
        if (!ok || n < low || n > high)
            throw std::runtime_error("invalid Tree/" + key.toStdString());
        return n;
    };
    auto number = [&](QString key, float fallback, float low, float high) {
        bool ok;
        float n = settings.value("Tree/" + key, fallback).toFloat(&ok);
        if (!ok || !std::isfinite(n) || n < low || n > high)
            throw std::runtime_error("invalid Tree/" + key.toStdString());
        return n;
    };

    c.iterations  = integer("iterations", c.iterations, 0, 6);
    c.sides       = integer("sides", c.sides, 3, 16);
    c.seed        = integer("seed", c.seed, 0, 1000000);
    c.trunkLength = number("trunk-length", c.trunkLength, 0.2f, 4.f);
    c.trunkRadius = number("trunk-radius", c.trunkRadius, 0.05f, 0.6f);
    c.lengthScale = number("length-scale", c.lengthScale, 0.5f, 0.9f);
    c.radiusScale = number("radius-scale", c.radiusScale, 0.4f, 0.85f);
    c.branchAngle = number("branch-angle", c.branchAngle, 15.f, 75.f);
    c.divergence  = number("divergence", c.divergence, 0.f, 180.f);
    c.jitter      = number("jitter", c.jitter, 0.f, 15.f);
    c.leaves      = settings.value("Tree/leaves", c.leaves).toBool();
    return c;
}

static void addTreeShape(RenderData& data, const std::string& path, glm::vec3 color) {
    RenderShapeData shape{};
    shape.ctm = glm::mat4(1.f);
    shape.primitive.type = PrimitiveType::PRIMITIVE_MESH;
    shape.primitive.meshfile = path;
    SceneMaterial& m = shape.primitive.material;
    m.clear();
    m.cAmbient = glm::vec4(color, 1.f);
    m.cDiffuse = glm::vec4(color, 1.f);
    data.shapes.push_back(shape);
}

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addPositionalArgument("config", "Path of the config file.");
    parser.process(a);

    auto positionalArgs = parser.positionalArguments();
    if (positionalArgs.size() != 1) {
        std::cerr << "Not enough arguments. Please provide a path to a config file (.ini) as a command-line argument." << std::endl;
        a.exit(1);
        return 1;
    }

    QSettings settings( positionalArgs[0], QSettings::IniFormat );
    QString iScenePath = settings.value("IO/scene").toString();
    QString oImagePath = settings.value("IO/output").toString();

    RenderData metaData;
    bool success = SceneParser::parse(iScenePath.toStdString(), metaData);

    if (!success) {
        std::cerr << "Error loading scene: \"" << iScenePath.toStdString() << "\"" << std::endl;
        a.exit(1);
        return 1;
    }

    std::optional<QTemporaryDir> treeFiles;
    if (settings.value("Tree/enabled", false).toBool()) {
        try {
            auto config = readTreeConfig(settings);
            treeFiles.emplace();
            if (!treeFiles->isValid())
                throw std::runtime_error("could not create tree mesh directory");

            auto bark = treeFiles->filePath("bark.obj").toStdString();
            auto leaves = treeFiles->filePath("leaves.obj").toStdString();
            LSystem(config).writeTree(bark, leaves);

            addTreeShape(metaData, bark, glm::vec3(0.34f, 0.19f, 0.10f));
            if (config.leaves)
                addTreeShape(metaData, leaves, glm::vec3(0.23f, 0.52f, 0.11f));
        } catch (const std::runtime_error& error) {
            std::cerr << "Error generating tree: " << error.what() << '\n';
            return 1;
        }
    }

    // Raytracing-relevant code starts here

    int width = settings.value("Canvas/width").toInt();
    int height = settings.value("Canvas/height").toInt();

    // Extracting data pointer from Qt's image API
    QImage image = QImage(width, height, QImage::Format_RGBX8888);
    image.fill(Qt::black);
    RGBA *data = reinterpret_cast<RGBA *>(image.bits());

    // Setting up the raytracer
    RayTracer::Config rtConfig{};
    rtConfig.enableShadow        = settings.value("Feature/shadows").toBool();
    rtConfig.enableReflection    = settings.value("Feature/reflect").toBool();
    rtConfig.enableRefraction    = settings.value("Feature/refract").toBool();

    rtConfig.enableTextureMap = settings.value("Feature/texture").toBool();

    if (rtConfig.enableTextureMap)
        rtConfig.textureFilterType = IniUtils::textureFilterTypeFromString(settings.value("Feature/texture-filter").toString());

    rtConfig.enableParallelism   = settings.value("Feature/parallel").toBool();

    rtConfig.enableSuperSample   = settings.value("Feature/super-sample").toBool();
    if (settings.contains("Settings/samples-per-pixel"))
        rtConfig.samplesPerPixel = settings.value("Settings/samples-per-pixel").toInt();
    if (settings.contains("Settings/super-sampler-pattern"))
        rtConfig.superSamplerPattern = IniUtils::superSamplerPatternFromString(settings.value("Settings/super-sampler-pattern").toString());

    rtConfig.enableAcceleration  = settings.value("Feature/acceleration").toBool();
    rtConfig.enableDepthOfField  = settings.value("Feature/depthoffield").toBool();
    rtConfig.maxRecursiveDepth   = settings.value("Settings/maximum-recursive-depth").toInt();
    rtConfig.onlyRenderNormals   = settings.value("Settings/only-render-normals").toBool();

    rtConfig.enableMipMapping = settings.value("Feature/mipmapping").toBool();
    rtConfig.mipDebugColors = settings.value("Feature/mip-debug-colors", false).toBool();

    if (rtConfig.textureFilterType == TextureFilterType::Trilinear && !rtConfig.enableMipMapping) {
        std::cerr << "Error: Trilinear filtering requires mip-mapping." << std::endl;
        a.exit(1);
        return 1;
    }

    RayTracer raytracer{ rtConfig };

    RayTraceScene rtScene{ width, height, metaData };
    try {
        raytracer.prepareScene(rtScene);
    } catch (const std::runtime_error& error) {
        std::cerr << "Error preparing scene: " << error.what() << std::endl;
        return 1;
    }

    // Note that we're passing `data` as a pointer (to its first element)
    // Recall from Lab 1 that you can access its elements like this: `data[i]`
    raytracer.render(data, rtScene);

    // Saving the image
    success = image.save(oImagePath);
    if (!success) {
        success = image.save(oImagePath, "PNG");
    }
    if (success) {
        std::cout << "Saved rendered image to \"" << oImagePath.toStdString() << "\"" << std::endl;
    } else {
        std::cerr << "Error: failed to save image to \"" << oImagePath.toStdString() << "\"" << std::endl;
    }

    a.exit();
    return 0;
}
