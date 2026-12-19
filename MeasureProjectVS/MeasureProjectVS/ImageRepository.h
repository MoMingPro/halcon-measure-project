#pragma once

#include <QString>
#include <QStringList>

// 图像集管理：定位 img 目录、按名称加载图像，并维护循环读取的游标。
class ImageRepository
{
public:
    static QStringList supportedNameFilters();
    static QString templateFileName();
    static QString locateDefaultImageFolder();

    bool loadFolder(const QString& folderPath);
    void clear();

    bool isEmpty() const;
    int count() const;
    QString folder() const;
    int currentIndex() const;
    QString currentPath() const;
    QString pathAt(int index) const;

    bool setCurrentIndex(int index);
    bool advanceCircular();

private:
    QString m_folder;
    QStringList m_paths;
    int m_index = -1;
};
