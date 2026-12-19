# 圆角矩形尺寸测量工作流

本目录包含一个 Visual Studio 桌面工程：

- `MeasureProjectVS/MeasureProjectVS.slnx`：Visual Studio + Qt VS Tools，x64。

应用层代码、界面和样式均重新实现，使用 Qt 6 Widgets 与 HALCON 12。运行时会从 `img` 图像集中建立圆角矩形形状模板，对每张图像查找目标、测量高度和宽度，并显示 OK/NG 结果和上一张 NG 图像。

仓库仅包含源码、Visual Studio 工程文件和示例图片；HALCON SDK、Qt 运行库和编译产物未包含在仓库中。

## 功能

- `读图`：按文件名顺序加载并显示下一张图像，读完循环回到第一张。
- `循环检测`：检测当前图像，并每秒自动加载、检测下一张图像。
- `停止循环检测`：停止定时循环，保留当前检测结果和上一张 NG 图像。
- 主显示区显示当前图像、形状边缘、测量线、目标数量、高宽数值和 NG 标记。
- 右下显示区显示最近一次 NG 图像、检测时间和该图像中的 NG 标记。
- HALCON 显示窗口按图像比例适配控件大小；改变窗口尺寸时会重新绘制图像和标注。
- 当某个方向的测量边不足两条时，该方向显示 `--` 并判定为 NG，不会越界访问测量结果。

## 检测逻辑

- 模板图像：`MeasureProjectVS/MeasureProjectVS/img/Image_20240909173015780.bmp`。
- 模板 ROI、形状模型、两个测量矩形和相机标定参数沿用原测量流程中的参数。
- 通过形状匹配得到每个目标的位置和角度，再使用两个方向的测头进行边缘测量，并通过相机参数和世界平面位姿将边缘点转换到世界坐标。
- 判定标准：高度 30 mm ± 0.2 mm、宽度 19 mm ± 0.2 mm；任一方向超出范围或测量无效即判为 NG。

## 代码结构

| 文件 | 职责 |
| --- | --- |
| `MainWindow.*` | 界面、图像循环、定时检测、结果渲染和 NG 回显 |
| `HalconView.*` | HALCON 窗口嵌入、图像显示、轮廓/区域叠加、坐标文字和尺寸同步 |
| `ImageRepository.*` | 定位 `img` 目录、加载图像列表和维护循环游标 |
| `ShapeMeasurer.*` | 模板建立、形状匹配、边缘测量、世界坐标转换和 OK/NG 判定 |

## 构建

需要以下环境：

- Qt 6.11.2 MSVC 2022 64-bit，Qt VS Tools 安装名称为 `6.11.2_msvc2022_64`。
- HALCON 12 x64 SDK。
- Visual Studio 工具集，工程当前使用 `v145`，可按本机环境调整。
- 环境变量 `HALCONROOT` 指向 HALCON 安装目录，例如 `C:\Halcon12`。

Visual Studio 直接打开 `MeasureProjectVS/MeasureProjectVS.slnx`，选择 `Debug|x64` 或 `Release|x64` 生成。

运行程序时，需要把 Qt 的 `bin` 和 `%HALCONROOT%\bin\x64-win64` 加入 `PATH`，或使用 `windeployqt` 与 HALCON 运行库完成部署。

## 图像目录

程序启动时会从当前目录和程序所在目录逐级向上查找 `img` 文件夹。`MeasureProjectVS/MeasureProjectVS/img` 目录保留了 17 张示例 BMP 图像。模板图像和标定参数是该示例流程的一部分，若要分析其他尺寸的工件，需要替换模板图像并同步调整 `ShapeMeasurer.cpp` 中的模板 ROI、测量 ROI、相机参数和尺寸判定值。
