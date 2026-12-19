#pragma once

#include <vector>

#include "HalconCpp.h"

struct MeasuredObject
{
    double row = 0.0;
    double column = 0.0;
    double angle = 0.0;
    double height = 0.0;
    double width = 0.0;
    bool heightValid = false;
    bool widthValid = false;
    bool isNg = true;
};

struct MeasurementResult
{
    HalconCpp::HObject annotationOverlay;
    HalconCpp::HObject ngOverlay;
    std::vector<MeasuredObject> objects;
    int ngCount = 0;
};

// 建立形状模板，并在新图像中计算所有圆角矩形的尺寸和 OK/NG 结果。
class ShapeMeasurer
{
public:
    ShapeMeasurer();
    ~ShapeMeasurer();

    ShapeMeasurer(const ShapeMeasurer&) = delete;
    ShapeMeasurer& operator=(const ShapeMeasurer&) = delete;

    void initialize(const HalconCpp::HObject& templateImage);
    MeasurementResult analyze(const HalconCpp::HObject& image) const;

    bool isInitialized() const;

private:
    HalconCpp::HTuple m_modelId;
    HalconCpp::HObject m_templateRegion;
    HalconCpp::HObject m_heightRoi;
    HalconCpp::HObject m_widthRoi;
    HalconCpp::HTuple m_cameraParameters;
    HalconCpp::HTuple m_worldPose;
    bool m_initialized = false;
};
