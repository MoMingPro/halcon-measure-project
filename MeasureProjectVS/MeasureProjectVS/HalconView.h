#pragma once

#include <QColor>
#include <QWidget>

#include "HalconCpp.h"

// 将 HALCON 窗口嵌入 Qt 控件，并提供图像、轮廓、区域和文字叠加入口。
class HalconView : public QWidget
{
    Q_OBJECT

public:
    explicit HalconView(QWidget* parent = nullptr);
    ~HalconView() override;

    static HalconCpp::HObject readImage(const QString& path);

    void showImage(const HalconCpp::HObject& image);
    void showObject(const HalconCpp::HObject& object,
                    const QColor& color,
                    int lineWidth,
                    bool filled = false);
    void showTextAt(const QString& text,
                    double imageRow,
                    double imageColumn,
                    const QColor& color);

signals:
    void viewportResized();

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void ensureWindow();
    void requireWindow();
    void configureWindow();
    void syncWindowExtents();
    void applyImagePart(const HalconCpp::HObject& image);

    HalconCpp::HTuple m_window;
    bool m_windowValid = false;
};
