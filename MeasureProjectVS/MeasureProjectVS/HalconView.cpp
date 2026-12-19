#include "HalconView.h"

#include <QDebug>
#include <QDir>
#include <QResizeEvent>
#include <QShowEvent>

#include <stdexcept>

using namespace HalconCpp;

namespace
{
HTuple toHtuple(const QString& text)
{
    const QByteArray bytes = text.toLocal8Bit();
    return HTuple(bytes.constData());
}

QString colorName(const QColor& color)
{
    return color.name(QColor::HexRgb);
}
}

HalconView::HalconView(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_NativeWindow, true);
    setMinimumSize(120, 90);
    setObjectName(QStringLiteral("halconView"));
}

HalconView::~HalconView()
{
    if (m_windowValid)
    {
        try
        {
            CloseWindow(m_window);
        }
        catch (...)
        {
        }
        m_windowValid = false;
    }
}

HObject HalconView::readImage(const QString& path)
{
    HObject image;
    const QString nativePath = QDir::toNativeSeparators(path);
    ReadImage(&image, toHtuple(nativePath));
    return image;
}

void HalconView::ensureWindow()
{
    if (m_windowValid)
        return;

    const qreal ratio = devicePixelRatioF();
    const int pixelWidth = qMax(1, qRound(width() * ratio));
    const int pixelHeight = qMax(1, qRound(height() * ratio));
    const Hlong parentHandle = static_cast<Hlong>(winId());

    try
    {
        OpenWindow(
            0,
            0,
            pixelWidth,
            pixelHeight,
            parentHandle,
            "visible",
            "",
            &m_window);
        m_windowValid = true;
        configureWindow();
        syncWindowExtents();
    }
    catch (const HException& exception)
    {
        m_windowValid = false;
        qWarning() << "Unable to create HALCON window:" << exception.ErrorMessage().Text();
    }
}

void HalconView::requireWindow()
{
    ensureWindow();
    if (!m_windowValid)
        throw std::runtime_error("HALCON 显示窗口初始化失败。");
}

void HalconView::configureWindow()
{
    try
    {
        SetWindowParam(m_window, "background_color", "black");
    }
    catch (...)
    {
    }

    try
    {
        SetFont(m_window, "-Consolas-14-*-0-*-*-1-");
    }
    catch (...)
    {
    }

    SetDraw(m_window, "margin");
    SetColor(m_window, "#16a34a");
    SetLineWidth(m_window, 2);
}

void HalconView::syncWindowExtents()
{
    if (!m_windowValid)
        return;

    const qreal ratio = devicePixelRatioF();
    const int pixelWidth = qMax(1, qRound(width() * ratio));
    const int pixelHeight = qMax(1, qRound(height() * ratio));

    try
    {
        SetWindowExtents(m_window, 0, 0, pixelWidth, pixelHeight);
    }
    catch (const HException& exception)
    {
        qWarning() << "Unable to resize HALCON window:" << exception.ErrorMessage().Text();
    }
}

void HalconView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    ensureWindow();
    syncWindowExtents();
    emit viewportResized();
}

void HalconView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_windowValid)
    {
        syncWindowExtents();
        emit viewportResized();
    }
}

void HalconView::applyImagePart(const HObject& image)
{
    HTuple imageWidthTuple;
    HTuple imageHeightTuple;
    GetImageSize(image, &imageWidthTuple, &imageHeightTuple);

    const double imageWidth = imageWidthTuple[0].D();
    const double imageHeight = imageHeightTuple[0].D();
    if (imageWidth <= 0.0 || imageHeight <= 0.0)
        return;

    HTuple windowRowTuple;
    HTuple windowColumnTuple;
    HTuple windowWidthTuple;
    HTuple windowHeightTuple;
    GetWindowExtents(
        m_window,
        &windowRowTuple,
        &windowColumnTuple,
        &windowWidthTuple,
        &windowHeightTuple);

    const double windowWidth = windowWidthTuple[0].D();
    const double windowHeight = windowHeightTuple[0].D();
    if (windowWidth <= 0.0 || windowHeight <= 0.0)
    {
        SetPart(m_window, 0, 0, imageHeight - 1.0, imageWidth - 1.0);
        return;
    }

    const double imageAspect = imageWidth / imageHeight;
    const double windowAspect = windowWidth / windowHeight;

    double row1 = 0.0;
    double column1 = 0.0;
    double row2 = imageHeight - 1.0;
    double column2 = imageWidth - 1.0;

    if (windowAspect > imageAspect)
    {
        const double visibleWidth = imageHeight * windowAspect;
        const double margin = (visibleWidth - imageWidth) / 2.0;
        column1 = -margin;
        column2 = imageWidth - 1.0 + margin;
    }
    else if (windowAspect < imageAspect)
    {
        const double visibleHeight = imageWidth / windowAspect;
        const double margin = (visibleHeight - imageHeight) / 2.0;
        row1 = -margin;
        row2 = imageHeight - 1.0 + margin;
    }

    SetPart(m_window, row1, column1, row2, column2);
}

void HalconView::showImage(const HObject& image)
{
    requireWindow();

    ClearWindow(m_window);
    applyImagePart(image);

    SetDraw(m_window, "margin");
    SetColor(m_window, "#16a34a");
    SetLineWidth(m_window, 2);
    DispObj(image, m_window);
}

void HalconView::showObject(const HObject& object,
                            const QColor& color,
                            int lineWidth,
                            bool filled)
{
    requireWindow();

    HTuple count;
    CountObj(object, &count);
    if (count.TupleLength() == 0 || count[0].L() == 0)
        return;

    SetColor(m_window, toHtuple(colorName(color)));
    SetLineWidth(m_window, lineWidth);
    SetDraw(m_window, filled ? "fill" : "margin");
    DispObj(object, m_window);
    SetDraw(m_window, "margin");
}

void HalconView::showTextAt(const QString& text,
                            double imageRow,
                            double imageColumn,
                            const QColor& color)
{
    requireWindow();

    if (text.isEmpty())
        return;

    HTuple partRow1;
    HTuple partColumn1;
    HTuple partRow2;
    HTuple partColumn2;
    GetPart(m_window, &partRow1, &partColumn1, &partRow2, &partColumn2);

    HTuple windowRow;
    HTuple windowColumn;
    HTuple windowWidth;
    HTuple windowHeight;
    GetWindowExtents(
        m_window,
        &windowRow,
        &windowColumn,
        &windowWidth,
        &windowHeight);

    const double partHeight = partRow2[0].D() - partRow1[0].D() + 1.0;
    const double partWidth = partColumn2[0].D() - partColumn1[0].D() + 1.0;
    if (partHeight <= 0.0 || partWidth <= 0.0)
        return;

    const double factorRow = windowHeight[0].D() / partHeight;
    const double factorColumn = windowWidth[0].D() / partWidth;
    const double displayRow = (imageRow - partRow1[0].D() + 0.5) * factorRow;
    const double displayColumn = (imageColumn - partColumn1[0].D() + 0.5) * factorColumn;

    SetPart(
        m_window,
        0,
        0,
        windowHeight[0].D() - 1.0,
        windowWidth[0].D() - 1.0);
    SetColor(m_window, toHtuple(colorName(color)));
    SetTposition(m_window, displayRow, displayColumn);
    WriteString(m_window, toHtuple(text));
    SetPart(m_window, partRow1, partColumn1, partRow2, partColumn2);
}
