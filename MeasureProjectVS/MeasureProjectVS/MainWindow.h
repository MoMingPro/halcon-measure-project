#pragma once

#include <QDateTime>
#include <QMainWindow>

#include "HalconCpp.h"
#include "ImageRepository.h"
#include "ShapeMeasurer.h"

class HalconView;
class QLabel;
class QPushButton;
class QTimer;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void buildUi();
    void placeInitialWindow();
    void initializeImageLibrary();

    bool loadNextImage();
    bool analyzeCurrentImage();
    void renderCurrentView();
    void renderLastNgView();

    void startLoop();
    void stopLoop(bool userRequested);
    void onReadClicked();
    void onLoopClicked();
    void onStopClicked();
    void onLoopTimeout();

    void updateUiState();
    void setStatusText(const QString& text);
    QString findTemplatePath() const;

    HalconView* m_currentView = nullptr;
    HalconView* m_lastNgView = nullptr;
    QPushButton* m_readButton = nullptr;
    QPushButton* m_loopButton = nullptr;
    QPushButton* m_stopButton = nullptr;
    QLabel* m_statusLabel = nullptr;
    QTimer* m_timer = nullptr;

    ImageRepository m_images;
    ShapeMeasurer m_measurer;

    HalconCpp::HObject m_currentImage;
    HalconCpp::HObject m_lastNgImage;
    MeasurementResult m_currentResult;
    MeasurementResult m_lastNgResult;
    QDateTime m_lastNgTime;

    QString m_imageFolder;
    bool m_templateReady = false;
    bool m_hasCurrentImage = false;
    bool m_hasCurrentResult = false;
    bool m_hasLastNg = false;
    bool m_running = false;
};
