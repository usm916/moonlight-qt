#pragma once

#include <QObject>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <memory>

/** @brief Own a child profile and restore the working directory before its removal. */
class InstanceProfile
{
public:
    /** @brief Create an owner-only temporary directory for this process. */
    InstanceProfile();
    /** @brief Leave the directory before deleting settings and caches on Windows. */
    ~InstanceProfile();
    /** @brief Return the temporary directory owned by this profile. */
    QTemporaryDir& directory();
private:
    QString m_PreviousDirectory;
    QTemporaryDir m_Directory;
};

/** @brief Start independent Moonlight processes with private, temporary settings. */
class InstanceLauncher : public QObject
{
    Q_OBJECT
public:
    /** @brief Create the launcher exposed to the PC and application menus. */
    explicit InstanceLauncher(QObject* parent = nullptr);

    /**
     * @brief Open a host's app browser without taking over the current window.
     * @param uuid Stable registered host identity.
     * @param name Display name for the new window.
     * @return Empty on successful process creation, otherwise an error for the UI.
     */
    Q_INVOKABLE QString openHost(QString uuid, QString name);

    /**
     * @brief Launch or resume an application in a separate, windowed process.
     * @param uuid Stable registered host identity.
     * @param appName Application name accepted by the existing stream CLI.
     * @return Empty on successful process creation, otherwise an error for the UI.
     */
    static QString openStream(QString uuid, QString appName);

    /**
     * @brief Copy inherited settings into a child-owned temporary profile before initialization.
     * @param environment Environment passed by the parent, containing the source path and format.
     * @param error Receives an error if a requested child profile cannot be created.
     * @return Temporary profile owner, or null for a normal launch or an error.
     */
    static std::unique_ptr<InstanceProfile> initializeProfile(const QProcessEnvironment& environment, QString& error);

private:
    /** @brief Sync the source and spawn a detached process without passing credentials in arguments. */
    static QString start(QStringList arguments, QString uuid = {}, QString name = {});
};
