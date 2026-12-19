#include "MainWindow.h"

#include "HalconView.h"

#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QGuiApplication>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

#include <stdexcept>

using namespace HalconCpp;

namespace
{
constexpr int kLoopIntervalMs = 1000;

QString errorMessage(const HException& exception)
{
    QString message = QString::fromLocal8Bit(exception.ErrorMessage().Text()).trimmed();
    if (message.isEmpty())
        message = QString::fromLocal8Bit(exception.ProcName().Text()).trimmed();
    if (message.isEmpty())
        message = QStringLiteral("HALCON 返回未知错误。");
    return message;
}

QString errorMessage(const std::exception& exception)
{
    return QString::fromUtf8(exception.what());
}
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    buildUi();

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::onLoopTimeout);

    connect(m_readButton, &QPushButton::clicked, this, &MainWindow::onReadClicked);
    connect(m_loopButton, &QPushButton::clicked, this, &MainWindow::onLoopClicked);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::onStopClicked);

    connect(m_currentView, &HalconView::viewportResized, this, [this]() {
        if (!m_hasCurrentImage)
            return;
        try
        {
            renderCurrentView();
        }
        catch (const HException& exception)
        {
            setStatusText(QStringLiteral("显示失败：") + errorMessage(exception));
        }
        catch (...)
        {
        }
    });

    connect(m_lastNgView, &HalconView::viewportResized, this, [this]() {
        if (!m_hasLastNg)
            return;
        try
        {
            renderLastNgView();
        }
        catch (const HException& exception)
        {
            setStatusText(QStringLiteral("显示失败：") + errorMessage(exception));
        }
        catch (...)
        {
        }
    });

    initializeImageLibrary();
    updateUiState();
    if (m_templateReady && !m_images.isEmpty())
        setStatusText(QStringLiteral("请点击“读图”加载第一张图像。"));

    QTimer::singleShot(0, this, [this]() {
        placeInitialWindow();
    });
}

MainWindow::~MainWindow()
{
    if (m_timer)
        m_timer->stop();
}

void MainWindow::buildUi()
{
    setWindowTitle(QStringLiteral("圆角矩形尺寸测量"));
    setMinimumSize(980, 600);

    QWidget* central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralWidget"));
    setCentralWidget(central);

    QHBoxLayout* rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(12, 12, 12, 12);
    rootLayout->setSpacing(12);

    QFrame* currentFrame = new QFrame(central);
    currentFrame->setObjectName(QStringLiteral("imageFrame"));
    QVBoxLayout* currentLayout = new QVBoxLayout(currentFrame);
    currentLayout->setContentsMargins(1, 1, 1, 1);
    m_currentView = new HalconView(currentFrame);
    m_currentView->setMinimumSize(560, 420);
    currentLayout->addWidget(m_currentView);
    rootLayout->addWidget(currentFrame, 4);

    QWidget* sideColumn = new QWidget(central);
    sideColumn->setObjectName(QStringLiteral("sideColumn"));
    sideColumn->setMinimumWidth(350);
    sideColumn->setMaximumWidth(400);
    QVBoxLayout* sideLayout = new QVBoxLayout(sideColumn);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(10);

    QGroupBox* controlGroup = new QGroupBox(QStringLiteral("检测控制"));
    QVBoxLayout* controlLayout = new QVBoxLayout(controlGroup);
    controlLayout->setContentsMargins(8, 10, 8, 8);
    controlLayout->setSpacing(8);

    m_readButton = new QPushButton(QStringLiteral("读图"));
    m_loopButton = new QPushButton(QStringLiteral("循环检测"));
    m_stopButton = new QPushButton(QStringLiteral("停止循环检测"));
    m_loopButton->setProperty("accent", true);

    m_readButton->setToolTip(QStringLiteral("加载下一张图像"));
    m_loopButton->setToolTip(QStringLiteral("检测当前图像，并每秒自动检测下一张图像"));
    m_stopButton->setToolTip(QStringLiteral("停止循环检测"));

    controlLayout->addWidget(m_readButton);
    controlLayout->addWidget(m_loopButton);
    controlLayout->addWidget(m_stopButton);

    m_statusLabel = new QLabel(QStringLiteral("正在初始化…"));
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(72);
    m_statusLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    controlLayout->addWidget(m_statusLabel);

    sideLayout->addWidget(controlGroup);

    QGroupBox* lastNgGroup = new QGroupBox(QStringLiteral("上一张 NG 图像"));
    QVBoxLayout* lastNgLayout = new QVBoxLayout(lastNgGroup);
    lastNgLayout->setContentsMargins(8, 10, 8, 8);
    m_lastNgView = new HalconView(lastNgGroup);
    m_lastNgView->setMinimumHeight(180);
    lastNgLayout->addWidget(m_lastNgView);
    sideLayout->addWidget(lastNgGroup, 1);

    rootLayout->addWidget(sideColumn, 0);

    statusBar()->setSizeGripEnabled(false);
}

void MainWindow::placeInitialWindow()
{
    const QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;

    const QRect available = screen->availableGeometry();
    const QSize preferred(1240, 680);
    const QSize maximum(
        qMax(minimumWidth(), available.width() - 40),
        qMax(minimumHeight(), available.height() - 80));
    QSize target = preferred.boundedTo(maximum);
    target = target.expandedTo(minimumSize());

    resize(target);
    move(
        available.x() + (available.width() - target.width()) / 2,
        available.y() + (available.height() - target.height()) / 2);
}

QString MainWindow::findTemplatePath() const
{
    if (m_imageFolder.isEmpty())
        return {};

    return QDir(m_imageFolder).filePath(ImageRepository::templateFileName());
}

void MainWindow::initializeImageLibrary()
{
    m_imageFolder = ImageRepository::locateDefaultImageFolder();
    if (m_imageFolder.isEmpty())
    {
        statusBar()->showMessage(QStringLiteral("未找到 img 图像目录"));
        setStatusText(QStringLiteral("未找到 img 图像目录，请将图像放在程序目录或工作目录的 img 文件夹中。"));
        return;
    }

    if (!m_images.loadFolder(m_imageFolder))
    {
        statusBar()->showMessage(QStringLiteral("图像目录为空"));
        setStatusText(QStringLiteral("img 图像目录中没有可用图像。"));
        return;
    }

    statusBar()->showMessage(
        QStringLiteral("图像目录：%1（%2 张）")
            .arg(QDir::toNativeSeparators(m_imageFolder))
            .arg(m_images.count()));

    const QString templatePath = findTemplatePath();
    if (!QFileInfo::exists(templatePath))
    {
        setStatusText(
            QStringLiteral("未找到模板图像：%1").arg(QFileInfo(templatePath).fileName()));
        return;
    }

    try
    {
        const HObject templateImage = HalconView::readImage(templatePath);
        m_measurer.initialize(templateImage);
        m_templateReady = m_measurer.isInitialized();
    }
    catch (const HException& exception)
    {
        setStatusText(QStringLiteral("模板初始化失败：") + errorMessage(exception));
        m_templateReady = false;
    }
    catch (const std::exception& exception)
    {
        setStatusText(QStringLiteral("模板初始化失败：") + errorMessage(exception));
        m_templateReady = false;
    }
    catch (...)
    {
        setStatusText(QStringLiteral("模板初始化失败：未知错误。"));
        m_templateReady = false;
    }
}

bool MainWindow::loadNextImage()
{
    if (m_images.isEmpty())
    {
        setStatusText(QStringLiteral("没有可读取的图像。"));
        return false;
    }

    const int previousIndex = m_images.currentIndex();
    if (!m_images.advanceCircular())
    {
        setStatusText(QStringLiteral("读取下一张图像失败。"));
        return false;
    }

    const QString path = m_images.currentPath();

    try
    {
        const HObject image = HalconView::readImage(path);
        m_currentView->showImage(image);

        m_currentImage = image;
        m_hasCurrentImage = true;
        m_hasCurrentResult = false;
        m_currentResult = MeasurementResult{};

        setStatusText(
            QStringLiteral("图像 %1 / %2：%3")
                .arg(m_images.currentIndex() + 1)
                .arg(m_images.count())
                .arg(QFileInfo(path).fileName()));
        updateUiState();
        return true;
    }
    catch (const HException& exception)
    {
        m_images.setCurrentIndex(previousIndex);
        setStatusText(
            QStringLiteral("读取失败：%1\n%2")
                .arg(QFileInfo(path).fileName())
                .arg(errorMessage(exception)));
    }
    catch (const std::exception& exception)
    {
        m_images.setCurrentIndex(previousIndex);
        setStatusText(
            QStringLiteral("读取失败：%1\n%2")
                .arg(QFileInfo(path).fileName())
                .arg(errorMessage(exception)));
    }
    catch (...)
    {
        m_images.setCurrentIndex(previousIndex);
        setStatusText(QStringLiteral("读取失败：未知错误。"));
    }

    return false;
}

bool MainWindow::analyzeCurrentImage()
{
    if (!m_hasCurrentImage || !m_templateReady)
        return false;

    try
    {
        const MeasurementResult result = m_measurer.analyze(m_currentImage);

        m_currentResult = result;
        m_hasCurrentResult = true;
        renderCurrentView();

        if (result.ngCount > 0)
        {
            m_lastNgImage = m_currentImage;
            m_lastNgResult = result;
            m_lastNgTime = QDateTime::currentDateTime();
            m_hasLastNg = true;
            renderLastNgView();
        }

        setStatusText(
            QStringLiteral("目标 %1 个，NG %2 个 | %3")
                .arg(result.objects.size())
                .arg(result.ngCount)
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))));
        return true;
    }
    catch (const HException& exception)
    {
        setStatusText(QStringLiteral("检测失败：") + errorMessage(exception));
    }
    catch (const std::exception& exception)
    {
        setStatusText(QStringLiteral("检测失败：") + errorMessage(exception));
    }
    catch (...)
    {
        setStatusText(QStringLiteral("检测失败：未知错误。"));
    }

    return false;
}

void MainWindow::renderCurrentView()
{
    if (!m_hasCurrentImage)
        return;

    m_currentView->showImage(m_currentImage);

    if (!m_hasCurrentResult)
        return;

    const MeasurementResult& result = m_currentResult;

    if (!result.objects.empty())
    {
        m_currentView->showObject(
            result.annotationOverlay,
            QColor(22, 163, 74),
            1,
            false);
    }

    if (result.ngCount > 0)
    {
        m_currentView->showObject(
            result.ngOverlay,
            QColor(220, 38, 38),
            3,
            false);
    }

    m_currentView->showTextAt(
        QStringLiteral("Rounded rectangles: %1").arg(result.objects.size()),
        40.0,
        40.0,
        QColor(220, 38, 38));

    for (const MeasuredObject& object : result.objects)
    {
        const QString heightText = object.heightValid
            ? QStringLiteral("h: %1").arg(object.height, 0, 'f', 4)
            : QStringLiteral("h: --");
        const QString widthText = object.widthValid
            ? QStringLiteral("w: %1").arg(object.width, 0, 'f', 4)
            : QStringLiteral("w: --");

        m_currentView->showTextAt(
            heightText,
            object.row + 100.0,
            object.column + 50.0,
            QColor(22, 163, 74));
        m_currentView->showTextAt(
            widthText,
            object.row - 100.0,
            object.column - 50.0,
            QColor(37, 99, 235));

        if (object.isNg)
        {
            m_currentView->showTextAt(
                QStringLiteral("NG"),
                object.row,
                object.column,
                QColor(220, 38, 38));
        }
    }
}

void MainWindow::renderLastNgView()
{
    if (!m_hasLastNg)
        return;

    m_lastNgView->showImage(m_lastNgImage);
    m_lastNgView->showObject(
        m_lastNgResult.ngOverlay,
        QColor(220, 38, 38),
        3,
        false);

    m_lastNgView->showTextAt(
        QStringLiteral("Previous NG image"),
        40.0,
        40.0,
        QColor(220, 38, 38));
    m_lastNgView->showTextAt(
        m_lastNgTime.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")),
        230.0,
        40.0,
        QColor(220, 38, 38));

    for (const MeasuredObject& object : m_lastNgResult.objects)
    {
        if (!object.isNg)
            continue;

        m_lastNgView->showTextAt(
            QStringLiteral("NG"),
            object.row,
            object.column,
            QColor(220, 38, 38));

        if (object.heightValid)
        {
            m_lastNgView->showTextAt(
                QStringLiteral("h: %1").arg(object.height, 0, 'f', 4),
                object.row + 100.0,
                object.column + 50.0,
                QColor(22, 163, 74));
        }

        if (object.widthValid)
        {
            m_lastNgView->showTextAt(
                QStringLiteral("w: %1").arg(object.width, 0, 'f', 4),
                object.row - 100.0,
                object.column - 50.0,
                QColor(37, 99, 235));
        }
    }
}

void MainWindow::updateUiState()
{
    m_readButton->setEnabled(!m_running && !m_images.isEmpty());
    m_loopButton->setEnabled(
        !m_running && m_hasCurrentImage && m_templateReady);
    m_stopButton->setEnabled(m_running);
}

void MainWindow::setStatusText(const QString& text)
{
    m_statusLabel->setText(text);
}

void MainWindow::onReadClicked()
{
    if (m_running)
        return;

    loadNextImage();
}

void MainWindow::startLoop()
{
    if (m_running || !m_hasCurrentImage || !m_templateReady)
        return;

    m_running = true;
    updateUiState();

    if (!analyzeCurrentImage())
    {
        stopLoop(false);
        return;
    }

    m_timer->start(kLoopIntervalMs);
}

void MainWindow::onLoopClicked()
{
    startLoop();
}

void MainWindow::stopLoop(bool userRequested)
{
    if (m_timer)
        m_timer->stop();

    if (!m_running)
        return;

    m_running = false;
    updateUiState();

    if (userRequested)
        setStatusText(QStringLiteral("循环检测已停止。"));
}

void MainWindow::onStopClicked()
{
    stopLoop(true);
}

void MainWindow::onLoopTimeout()
{
    if (!m_running)
        return;

    if (!loadNextImage() || !analyzeCurrentImage())
    {
        stopLoop(false);
        return;
    }

    m_timer->start(kLoopIntervalMs);
}
