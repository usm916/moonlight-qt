#include "settings/hostresolution.h"

#include <QCoreApplication>
#include <QTemporaryDir>

#include <cassert>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("MoonlightTest"));
    QCoreApplication::setApplicationName(QStringLiteral("HostResolution"));

    QTemporaryDir directory;
    assert(directory.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());

    const QString first = QStringLiteral("host-a");
    const QString second = QStringLiteral("host-b");
    const QSize custom(1512, 1550);
    const QSize preset(1920, 1080);

    assert(!HostResolution::load(first).isValid());
    assert(HostResolution::save(first, custom));
    assert(HostResolution::save(second, preset));
    assert(HostResolution::load(first) == custom);
    assert(HostResolution::load(second) == preset);
    assert(!HostResolution::save(first, QSize(255, 1550)));
    assert(!HostResolution::save(first, QSize(1512, 8193)));
    assert(!HostResolution::save({}, custom));
    assert(HostResolution::load(first) == custom);

    assert(HostResolution::save(first, {}));
    assert(!HostResolution::load(first).isValid());
    assert(HostResolution::load(second) == preset);

    QSettings().setValue(QStringLiteral("hostResolutions/host-a"), QSize(0, 1080));
    assert(!HostResolution::load(first).isValid());
    return 0;
}
