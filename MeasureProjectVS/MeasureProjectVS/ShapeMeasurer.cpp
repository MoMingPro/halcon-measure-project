#include "ShapeMeasurer.h"

#include <cmath>
#include <stdexcept>

using namespace HalconCpp;

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kDegToRad = kPi / 180.0;
constexpr double kAnchorRow = 2230.0;
constexpr double kAnchorColumn = 1255.0;
constexpr double kNominalHeight = 30.0;
constexpr double kNominalWidth = 19.0;
constexpr double kTolerance = 0.2;
constexpr double kNgCircleRadius = 300.0;

HTuple makeTuple(const double* values, size_t count)
{
    std::vector<double> copy(values, values + count);
    return HTuple(copy.data(), static_cast<Hlong>(copy.size()));
}

void appendIconic(HObject& target, const HObject& part)
{
    HObject merged;
    ConcatObj(target, part, &merged);
    target = merged;
}

class MeasureGuard
{
public:
    ~MeasureGuard()
    {
        if (handle.TupleLength() > 0)
        {
            try
            {
                CloseMeasure(handle);
            }
            catch (...)
            {
            }
        }
    }

    HTuple handle;
};

void measureAxis(const HObject& image,
                 const HObject& roi,
                 const HTuple& imageWidth,
                 const HTuple& imageHeight,
                 HTuple* edgeRows,
                 HTuple* edgeColumns)
{
    HTuple centerRow;
    HTuple centerColumn;
    HTuple phi;
    HTuple length1;
    HTuple length2;
    SmallestRectangle2(roi, &centerRow, &centerColumn, &phi, &length1, &length2);

    MeasureGuard measure;
    GenMeasureRectangle2(
        centerRow,
        centerColumn,
        phi,
        length1,
        length2,
        imageWidth,
        imageHeight,
        "nearest_neighbor",
        &measure.handle);

    HTuple amplitudes;
    HTuple distances;
    MeasurePos(
        image,
        measure.handle,
        1,
        30,
        "all",
        "all",
        edgeRows,
        edgeColumns,
        &amplitudes,
        &distances);
}

bool distanceInWorld(const HTuple& cameraParameters,
                     const HTuple& worldPose,
                     const HTuple& edgeRows,
                     const HTuple& edgeColumns,
                     double* distance)
{
    if (edgeRows.TupleLength() < 2 || edgeColumns.TupleLength() < 2)
        return false;

    HTuple worldX;
    HTuple worldY;
    ImagePointsToWorldPlane(
        cameraParameters,
        worldPose,
        edgeRows,
        edgeColumns,
        "mm",
        &worldX,
        &worldY);

    if (worldX.TupleLength() < 2 || worldY.TupleLength() < 2)
        return false;

    HTuple value;
    DistancePp(
        HTuple(worldX[0].D()),
        HTuple(worldY[0].D()),
        HTuple(worldX[1].D()),
        HTuple(worldY[1].D()),
        &value);

    if (value.TupleLength() == 0)
        return false;

    *distance = value[0].D();
    return true;
}
}

ShapeMeasurer::ShapeMeasurer() = default;

ShapeMeasurer::~ShapeMeasurer()
{
    if (m_initialized)
    {
        try
        {
            ClearShapeModel(m_modelId);
        }
        catch (...)
        {
        }
    }
}

void ShapeMeasurer::initialize(const HObject& templateImage)
{
    if (m_initialized)
    {
        try
        {
            ClearShapeModel(m_modelId);
        }
        catch (...)
        {
        }
    }

    m_initialized = false;
    m_modelId.Clear();
    m_templateRegion.Clear();
    m_heightRoi.Clear();
    m_widthRoi.Clear();

    HObject templateRoi;
    GenRectangle2(
        &templateRoi,
        kAnchorRow,
        kAnchorColumn,
        -30.0 * kDegToRad,
        292.04,
        220.582);

    HObject reducedImage;
    ReduceDomain(templateImage, templateRoi, &reducedImage);

    HTuple usedThreshold;
    BinaryThreshold(
        reducedImage,
        &m_templateRegion,
        "max_separability",
        "dark",
        &usedThreshold);

    GenRectangle2(
        &m_heightRoi,
        kAnchorRow,
        kAnchorColumn,
        -30.0 * kDegToRad,
        368.826,
        46.2908);
    GenRectangle2(
        &m_widthRoi,
        kAnchorRow,
        kAnchorColumn,
        60.0 * kDegToRad,
        416.156,
        48.0428);

    const double cameraValues[] = {
        0.0122112,
        -362.042,
        3.44995e-006,
        3.45e-006,
        1213.31,
        1018.57,
        2448.0,
        2048.0
    };
    m_cameraParameters = makeTuple(cameraValues, sizeof(cameraValues) / sizeof(cameraValues[0]));

    const double worldPoseValues[] = {
        0.00699973,
        0.000429444,
        0.222212,
        359.589,
        359.31,
        358.55,
        0.0
    };
    m_worldPose = makeTuple(worldPoseValues, sizeof(worldPoseValues) / sizeof(worldPoseValues[0]));

    HTuple modelId;
    CreateShapeModel(
        reducedImage,
        4,
        0.0,
        360.0 * kDegToRad,
        1.0 * kDegToRad,
        "auto",
        "use_polarity",
        30,
        20,
        &modelId);

    m_modelId = modelId;
    m_initialized = true;
}

bool ShapeMeasurer::isInitialized() const
{
    return m_initialized;
}

MeasurementResult ShapeMeasurer::analyze(const HObject& image) const
{
    if (!m_initialized)
        throw std::runtime_error("形状模板尚未初始化。");

    MeasurementResult result;
    GenEmptyObj(&result.annotationOverlay);
    GenEmptyObj(&result.ngOverlay);

    HTuple rows;
    HTuple columns;
    HTuple angles;
    HTuple scores;
    FindShapeModel(
        image,
        m_modelId,
        0.0,
        360.0 * kDegToRad,
        0.5,
        0,
        0.5,
        "least_squares",
        4,
        0.9,
        &rows,
        &columns,
        &angles,
        &scores);

    const Hlong count = rows.TupleLength();
    if (count == 0)
        return result;

    HTuple imageWidth;
    HTuple imageHeight;
    GetImageSize(image, &imageWidth, &imageHeight);

    result.objects.reserve(static_cast<size_t>(count));

    for (Hlong index = 0; index < count; ++index)
    {
        const double row = rows[index].D();
        const double column = columns[index].D();
        const double angle = angles[index].D();

        HTuple homography;
        VectorAngleToRigid(
            kAnchorRow,
            kAnchorColumn,
            0.0,
            row,
            column,
            angle,
            &homography);

        HObject transformedRegion;
        AffineTransRegion(
            m_templateRegion,
            &transformedRegion,
            homography,
            "nearest_neighbor");
        appendIconic(result.annotationOverlay, transformedRegion);

        HObject transformedHeightRoi;
        HObject transformedWidthRoi;
        AffineTransRegion(
            m_heightRoi,
            &transformedHeightRoi,
            homography,
            "nearest_neighbor");
        AffineTransRegion(
            m_widthRoi,
            &transformedWidthRoi,
            homography,
            "nearest_neighbor");

        HTuple heightEdgeRows;
        HTuple heightEdgeColumns;
        measureAxis(
            image,
            transformedHeightRoi,
            imageWidth,
            imageHeight,
            &heightEdgeRows,
            &heightEdgeColumns);

        HTuple widthEdgeRows;
        HTuple widthEdgeColumns;
        measureAxis(
            image,
            transformedWidthRoi,
            imageWidth,
            imageHeight,
            &widthEdgeRows,
            &widthEdgeColumns);

        if (heightEdgeRows.TupleLength() > 0)
        {
            HObject heightContour;
            GenContourPolygonXld(
                &heightContour,
                heightEdgeRows,
                heightEdgeColumns);
            appendIconic(result.annotationOverlay, heightContour);
        }

        if (widthEdgeRows.TupleLength() > 0)
        {
            HObject widthContour;
            GenContourPolygonXld(
                &widthContour,
                widthEdgeRows,
                widthEdgeColumns);
            appendIconic(result.annotationOverlay, widthContour);
        }

        MeasuredObject object;
        object.row = row;
        object.column = column;
        object.angle = angle;

        double height = 0.0;
        double width = 0.0;
        const bool heightValid = distanceInWorld(
            m_cameraParameters,
            m_worldPose,
            heightEdgeRows,
            heightEdgeColumns,
            &height);
        const bool widthValid = distanceInWorld(
            m_cameraParameters,
            m_worldPose,
            widthEdgeRows,
            widthEdgeColumns,
            &width);

        object.heightValid = heightValid;
        object.widthValid = widthValid;

        if (heightValid)
            object.height = height;
        if (widthValid)
            object.width = width;

        object.isNg =
            !heightValid ||
            !widthValid ||
            std::abs(object.height - kNominalHeight) > kTolerance ||
            std::abs(object.width - kNominalWidth) > kTolerance;

        if (object.isNg)
        {
            HObject ngCircle;
            GenCircle(&ngCircle, row, column, kNgCircleRadius);
            appendIconic(result.ngOverlay, ngCircle);
            ++result.ngCount;
        }

        result.objects.push_back(object);
    }

    return result;
}
