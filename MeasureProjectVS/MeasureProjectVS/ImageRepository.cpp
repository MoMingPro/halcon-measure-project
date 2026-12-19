#include "ImageRepository.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>

namespace
{
bool containsImages(const QString& folderPath)
{
    QDir dir(folderPath);
    if (!dir.exists())
        return false;

    const QFileInfoList files = dir.entryInfoList(
        ImageRepository::supportedNameFilters(),
        QDir::Files | QDir::Readable,
        QDir::Name | QDir::IgnoreCase);
    return !files.isEmpty();
}

QString findImageFolderBelow(const QString& startPath)
{
    QDir dir(startPath);
    if (!dir.exists())
        return {};

    for (int depth = 0; depth < 8; ++depth)
    {
        const QString candidate = dir.filePath(QStringLiteral("img"));
        if (containsImages(candidate))
            return QDir(candidate).canonicalPath();

        if (!dir.cdUp())
            break;
    }

    return {};
}
}

QStringList ImageRepository::supportedNameFilters()
{
    return {
        QStringLiteral("*.bmp"),
        QStringLiteral("*.jpg"),
        QStringLiteral("*.jpeg"),
        QStringLiteral("*.png"),
        QStringLiteral("*.tif"),
        QStringLiteral("*.tiff"),
        QStringLiteral("*.gif")
    };
}

QString ImageRepository::templateFileName()
{
    return QStringLiteral("Image_20240909173015780.bmp");
}

QString ImageRepository::locateDefaultImageFolder()
{
    const QStringList starts = {
        QCoreApplication::applicationDirPath(),
        QDir::currentPath()
    };

    for (const QString& start : starts)
    {
        const QString folder = findImageFolderBelow(start);
        if (!folder.isEmpty())
            return folder;
    }

    return {};
}

bool ImageRepository::loadFolder(const QString& folderPath)
{
    clear();

    m_folder = QDir(folderPath).canonicalPath();
    if (m_folder.isEmpty() || !containsImages(m_folder))
    {
        m_folder.clear();
        return false;
    }

    const QDir dir(m_folder);
    const QFileInfoList files = dir.entryInfoList(
        supportedNameFilters(),
        QDir::Files | QDir::Readable,
        QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo& file : files)
        m_paths.append(file.absoluteFilePath());

    return !m_paths.isEmpty();
}

void ImageRepository::clear()
{
    m_folder.clear();
    m_paths.clear();
    m_index = -1;
}

bool ImageRepository::isEmpty() const
{
    return m_paths.isEmpty();
}

int ImageRepository::count() const
{
    return m_paths.size();
}

QString ImageRepository::folder() const
{
    return m_folder;
}

int ImageRepository::currentIndex() const
{
    return m_index;
}

QString ImageRepository::currentPath() const
{
    return pathAt(m_index);
}

QString ImageRepository::pathAt(int index) const
{
    if (index < 0 || index >= m_paths.size())
        return {};
    return m_paths.at(index);
}

bool ImageRepository::setCurrentIndex(int index)
{
    if (index < -1 || index >= m_paths.size())
        return false;

    m_index = index;
    return true;
}

bool ImageRepository::advanceCircular()
{
    if (m_paths.isEmpty())
        return false;

    m_index = (m_index + 1) % m_paths.size();
    return true;
}
