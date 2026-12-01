#include "instancelauncher.h"
#include "settings/hostresolution.h"

#include <QCoreApplication>
#include <QDir>
#include <QProcess>
#include <QSettings>
#include <QTemporaryFile>
#include <QFileInfo>
#include <QRegularExpression>

InstanceProfile::InstanceProfile()
    : m_PreviousDirectory(QDir::currentPath()),
      m_Directory(QDir::tempPath() + "/Moonlight-instance-XXXXXX")
{
}

InstanceProfile::~InstanceProfile()
{
    if (!QDir::setCurrent(m_PreviousDirectory)) {
        QDir::setCurrent(QDir::tempPath());
    }
}

QTemporaryDir& InstanceProfile::directory()
{
    return m_Directory;
}

InstanceLauncher::InstanceLauncher(QObject* parent)
    : QObject(parent)
{
}

QString InstanceLauncher::openHost(QString uuid, QString name)
{
    if (uuid.isEmpty()) {
        return tr("The selected PC is no longer available.");
    }
    return start({}, uuid, name);
}

QString InstanceLauncher::openStream(QString uuid, QString appName)
{
    if (uuid.isEmpty() || appName.isEmpty()) {
        return tr("The selected application is no longer available.");
    }
    QStringList arguments {"stream", "--display-mode", "windowed", "--no-quit-after",
                           "--no-background-gamepad", "--capture-system-keys", "never"};
    const auto resolution = HostResolution::load(uuid);
    if (resolution.isValid()) {
        arguments << "--resolution" << QString::number(resolution.width()) + "x" + QString::number(resolution.height());
    }
    arguments << "--" << uuid << appName;
    return start(arguments);
}

QString InstanceLauncher::start(QStringList arguments, QString uuid, QString name)
{
    QSettings settings;
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        return tr("Unable to read settings for the new window.");
    }

    // A launch-owned snapshot survives even if this process is itself a child and exits.
    QString snapshotPath;
    {
        QTemporaryFile snapshot(QDir::tempPath() + "/Moonlight-launch-XXXXXX.ini");
        if (!snapshot.open()) {
            return tr("Unable to create temporary settings for the new window.");
        }
        snapshotPath = snapshot.fileName();
        snapshot.setAutoRemove(false);
    } // Release the Windows temporary-file handle before QSettings replaces the file.
    {
        QSettings copy(snapshotPath, QSettings::IniFormat);
        copy.setFallbacksEnabled(false);
        for (const auto& key : settings.allKeys()) {
            copy.setValue(key, settings.value(key));
        }
        copy.sync();
        if (copy.status() != QSettings::NoError) {
            QFile::remove(snapshotPath);
            return tr("Unable to save temporary settings for the new window.");
        }
    }

    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("MOONLIGHT_INSTANCE_SOURCE", snapshotPath);
    environment.insert("MOONLIGHT_INSTANCE_FORMAT", QString::number(QSettings::IniFormat));
    environment.insert("MOONLIGHT_INSTANCE_HOST_UUID", uuid);
    environment.insert("MOONLIGHT_INSTANCE_HOST_NAME", name);

    QProcess process;
    process.setProgram(QCoreApplication::applicationFilePath());
    process.setArguments(arguments);
    // A child must not keep its parent's temporary directory open on Windows.
    process.setWorkingDirectory(QCoreApplication::applicationDirPath());
    process.setProcessEnvironment(environment);
    if (!process.startDetached()) {
        QFile::remove(snapshotPath);
        return tr("Unable to open a new Moonlight window: %1").arg(process.errorString());
    }
    // The detached child now owns and removes the launch snapshot.
    return {};
}

std::unique_ptr<InstanceProfile> InstanceLauncher::initializeProfile(const QProcessEnvironment& environment, QString& error)
{
    error.clear();
    if (!environment.contains("MOONLIGHT_INSTANCE_SOURCE")) {
        return nullptr;
    }

    const auto sourcePath = environment.value("MOONLIGHT_INSTANCE_SOURCE");
    bool validFormat;
    const int format = environment.value("MOONLIGHT_INSTANCE_FORMAT").toInt(&validFormat);
    if (sourcePath.isEmpty() || !validFormat || format != QSettings::IniFormat) {
        error = tr("Invalid settings source for the new window.");
        return nullptr;
    }

    const QFileInfo sourceInfo(sourcePath);
    const QRegularExpression snapshotName("^Moonlight-launch-[A-Za-z0-9]+\\.ini$");
    if (sourceInfo.absolutePath() != QDir::tempPath() || sourceInfo.isSymLink() ||
            !snapshotName.match(sourceInfo.fileName()).hasMatch()) {
        error = tr("Invalid settings source for the new window.");
        return nullptr;
    }
    QSettings source(sourcePath, static_cast<QSettings::Format>(format));
    source.setFallbacksEnabled(false);
    const auto keys = source.allKeys();
    if (source.status() != QSettings::NoError || keys.isEmpty()) {
        error = tr("Unable to read settings for the new window.");
        return nullptr;
    }

    auto profile = std::make_unique<InstanceProfile>();
    if (!profile->directory().isValid()) {
        error = tr("Unable to create temporary settings for the new window.");
        return nullptr;
    }

    // Default QSettings prefers the organization domain on macOS, even in INI format.
    auto organization = QCoreApplication::organizationName();
#ifdef Q_OS_MACOS
    if (!QCoreApplication::organizationDomain().isEmpty()) {
        organization = QCoreApplication::organizationDomain();
    }
#endif
    // Do not redirect defaults until a complete copy has been written successfully.
    const auto settingsPath = profile->directory().filePath(organization + "/" +
                                                            QCoreApplication::applicationName() + ".ini");
    QSettings copy(settingsPath, QSettings::IniFormat);
    copy.setFallbacksEnabled(false);
    for (const auto& key : keys) {
        copy.setValue(key, source.value(key));
    }
    // Keep secondary windows out of full screen and avoid controlling an unfocused host.
    copy.setValue("windowmode", 2);
    copy.setValue("uidisplaymode", 0);
    copy.setValue("backgroundgamepad", false);
    copy.setValue("capturesyskeys", 0);
    copy.setValue("quitAppAfter", false);
    copy.setValue("syncclipboard", false);
    copy.setValue("richpresence", false);
    copy.sync();
    QFile::remove(sourcePath);
    if (copy.status() != QSettings::NoError) {
        error = tr("Unable to save temporary settings for the new window.");
        return nullptr;
    }

    if (!QDir::setCurrent(profile->directory().path())) {
        error = tr("Unable to open temporary settings for the new window.");
        return nullptr;
    }
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, profile->directory().path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, profile->directory().path());
    return profile;
}
