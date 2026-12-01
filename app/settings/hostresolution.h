#pragma once

#include <QSettings>
#include <QSize>

namespace HostResolution
{
constexpr int MinimumDimension = 256;
constexpr int MaximumDimension = 8192;

inline bool isSupported(const QSize& size)
{
    return size.width() >= MinimumDimension && size.width() <= MaximumDimension &&
           size.height() >= MinimumDimension && size.height() <= MaximumDimension;
}

inline QSize load(const QString& hostId)
{
    if (hostId.isEmpty()) {
        return {};
    }

    const QSize size = QSettings().value(QStringLiteral("hostResolutions/") + hostId).toSize();
    return isSupported(size) ? size : QSize();
}

inline bool save(const QString& hostId, const QSize& size)
{
    if (hostId.isEmpty() || (size != QSize() && !isSupported(size))) {
        return false;
    }

    QSettings settings;
    const auto key = QStringLiteral("hostResolutions/") + hostId;
    if (size == QSize()) {
        settings.remove(key);
    }
    else {
        settings.setValue(key, size);
    }
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}
