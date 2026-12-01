#include "gui/instancelauncher.h"
#include "settings/hostresolution.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryFile>
#include <QThread>
#include <QtTest>

/** @brief Write a child-process report without recording actual user credentials. */
static void writeReport(const QString& path, const QJsonObject& object)
{
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(object).toJson());
    }
}

/** @brief Run a real detached child against synthetic settings, without loading any networking. */
static int childMain()
{
    const QString reportDir = qEnvironmentVariable("MOONLIGHT_TEST_REPORT");
    QString error;
    auto profile = InstanceLauncher::initializeProfile(QProcessEnvironment::systemEnvironment(), error);
    if (!profile || !error.isEmpty()) {
        writeReport(reportDir + "/error.json", {{"error", error}});
        return 2;
    }
    if (qEnvironmentVariableIsSet("MOONLIGHT_TEST_RELAY")) {
        qunsetenv("MOONLIGHT_TEST_RELAY");
        qputenv("MOONLIGHT_TEST_PARENT_PROFILE", profile->directory().path().toUtf8());
        error = InstanceLauncher::openStream("nested-host", "Desktop");
        return error.isEmpty() ? 0 : 3;
    }
    const auto pid = QString::number(QCoreApplication::applicationPid());
    const auto path = profile->directory().path();
    {
        QSettings settings;
        auto report = QJsonObject {
            {"pid", pid}, {"profile", path}, {"settings", settings.fileName()},
            {"parent_profile", qEnvironmentVariable("MOONLIGHT_TEST_PARENT_PROFILE")},
            {"uuid", qEnvironmentVariable("MOONLIGHT_INSTANCE_HOST_UUID")},
            {"name", qEnvironmentVariable("MOONLIGHT_INSTANCE_HOST_NAME")},
            {"arguments", QJsonArray::fromStringList(QCoreApplication::arguments().mid(1))},
            {"identity", settings.value("uniqueid").toString()},
            {"snapshot_removed", !QFile::exists(qEnvironmentVariable("MOONLIGHT_INSTANCE_SOURCE"))},
            {"certificate", QString::fromLatin1(settings.value("certificate").toByteArray().toBase64())},
            {"key", QString::fromLatin1(settings.value("key").toByteArray().toBase64())},
            {"fps", settings.value("fps").toInt()},
            {"windowmode", settings.value("windowmode").toInt()},
            {"uidisplaymode", settings.value("uidisplaymode").toInt()},
            {"backgroundgamepad", settings.value("backgroundgamepad").toBool()},
            {"quitAppAfter", settings.value("quitAppAfter").toBool()},
            {"syncclipboard", settings.value("syncclipboard").toBool()},
            {"folder", settings.value("hostFolders/v1").toString()},
            {"host", settings.value("hosts/1/uuid").toString()},
        };
        settings.setValue("fps", 17);
        settings.setValue("hostFolders/v1", "child-only");
        settings.sync();
        writeReport(reportDir + "/ready-" + pid + ".json", report);
    }
    QElapsedTimer timer;
    timer.start();
    while (!QFile::exists(reportDir + "/release") && timer.elapsed() < 30000) {
        QThread::msleep(20);
    }
    profile.reset();
    writeReport(reportDir + "/done-" + pid + ".json", {{"removed", !QDir(path).exists()}});
    return 0;
}

/** @brief Exercise production process creation, identity inheritance, isolation and cleanup. */
class InstancesTest : public QObject
{
    Q_OBJECT
private:
    std::unique_ptr<QTemporaryDir> m_Root;
    QString m_Reports;

    /** @brief Return all reports emitted by ready child processes. */
    QList<QJsonObject> reports()
    {
        QList<QJsonObject> result;
        for (const auto& name : QDir(m_Reports).entryList({"ready-*.json"}, QDir::Files)) {
            QFile file(m_Reports + "/" + name);
            if (file.open(QIODevice::ReadOnly)) {
                const auto report = QJsonDocument::fromJson(file.readAll()).object();
                if (!report.isEmpty()) result.append(report);
            }
        }
        return result;
    }

private slots:
    void init()
    {
        m_Root = std::make_unique<QTemporaryDir>();
        QVERIFY(m_Root->isValid());
        m_Reports = m_Root->filePath("reports");
        QVERIFY(QDir().mkpath(m_Reports));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_Root->path());
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, m_Root->path());
        qputenv("MOONLIGHT_TEST_REPORT", m_Reports.toUtf8());
        QSettings settings;
        settings.setValue("uniqueid", "synthetic-pairing");
        settings.setValue("key", QByteArray("synthetic-key\0with-bytes", 24));
        settings.setValue("certificate", QByteArray("synthetic-certificate"));
        settings.setValue("fps", 30);
        settings.setValue("windowmode", 0);
        settings.setValue("uidisplaymode", 2);
        settings.setValue("quitAppAfter", true);
        settings.setValue("backgroundgamepad", true);
        settings.setValue("syncclipboard", true);
        settings.setValue("hostFolders/v1", "folders-and-current-location");
        settings.beginWriteArray("hosts", 1);
        settings.setArrayIndex(0);
        settings.setValue("uuid", "stable-host-uuid");
        settings.endArray();
        settings.sync();
        QCOMPARE(settings.status(), QSettings::NoError);
    }

    void cleanup()
    {
        QFile release(m_Reports + "/release");
        QVERIFY(release.open(QIODevice::WriteOnly));
        release.close();
        for (const auto& report : reports()) {
            const auto done = m_Reports + "/done-" + report.value("pid").toString() + ".json";
            QTRY_VERIFY(QFile::exists(done));
            QVERIFY(!QDir(report.value("profile").toString()).exists());
        }
        qunsetenv("MOONLIGHT_TEST_RELAY");
        qunsetenv("MOONLIGHT_TEST_REPORT");
    }

    void normalLaunch()
    {
        QString error;
        const auto cwd = QDir::currentPath();
        const auto settingsFile = QSettings().fileName();
        QVERIFY(!InstanceLauncher::initializeProfile(QProcessEnvironment(), error));
        QVERIFY(error.isEmpty());
        QCOMPARE(QDir::currentPath(), cwd);
        QCOMPARE(QSettings().fileName(), settingsFile);
    }

    void invalidSource_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("format");
        QTest::newRow("empty") << QString() << "1";
        QTest::newRow("invalid-format") << "anything" << "invalid";
        QTest::newRow("unsupported-format") << "anything" << "42";
        QTest::newRow("personal-file-rejected") << "personal-settings.ini" << "1";
        QTest::newRow("missing-snapshot") << QDir::tempPath() + "/Moonlight-launch-Abc123.ini" << "1";
    }

    void invalidSource()
    {
        QFETCH(QString, path);
        QFETCH(QString, format);
        QProcessEnvironment env;
        env.insert("MOONLIGHT_INSTANCE_SOURCE", path);
        env.insert("MOONLIGHT_INSTANCE_FORMAT", format);
        QString error;
        const auto cwd = QDir::currentPath();
        QVERIFY(!InstanceLauncher::initializeProfile(env, error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(QDir::currentPath(), cwd);
        QVERIFY(QSettings().value("uniqueid").toString() == "synthetic-pairing");
    }

    void invalidSelection()
    {
        InstanceLauncher launcher;
        QVERIFY(!launcher.openHost({}, "Missing").isEmpty());
        QVERIFY(!InstanceLauncher::openStream({}, "Desktop").isEmpty());
        QVERIFY(!InstanceLauncher::openStream("host", {}).isEmpty());
        QVERIFY(reports().isEmpty());
    }

    void parallelWindowsAndArguments()
    {
        InstanceLauncher launcher;
        const auto launchError = launcher.openHost("stable-host-uuid", QString::fromUtf8("PC 日本語"));
        QVERIFY2(launchError.isEmpty(), qPrintable(launchError));
        QTRY_COMPARE(reports().size(), 1);
        const auto first = reports().first();
        QCOMPARE(first.value("uuid").toString(), QString("stable-host-uuid"));
        QCOMPARE(first.value("name").toString(), QString::fromUtf8("PC 日本語"));
        QCOMPARE(first.value("fps").toInt(), 30);
        QVERIFY(first.value("snapshot_removed").toBool());
        QCOMPARE(first.value("certificate").toString(), QString::fromLatin1(QByteArray("synthetic-certificate").toBase64()));
        QCOMPARE(first.value("host").toString(), QString("stable-host-uuid"));
        QCOMPARE(first.value("folder").toString(), QString("folders-and-current-location"));
        QCOMPARE(first.value("identity").toString(), QString("synthetic-pairing"));
        QCOMPARE(first.value("key").toString(), QString::fromLatin1(QByteArray("synthetic-key\0with-bytes", 24).toBase64()));
        QCOMPARE(first.value("windowmode").toInt(), 2);
        QCOMPARE(first.value("uidisplaymode").toInt(), 0);
        QVERIFY(!first.value("backgroundgamepad").toBool());
        QVERIFY(!first.value("quitAppAfter").toBool());
        QVERIFY(!first.value("syncclipboard").toBool());
        QSettings settings;
        QCOMPARE(settings.value("fps").toInt(), 30);
        QCOMPARE(settings.value("hostFolders/v1").toString(), QString("folders-and-current-location"));
        settings.setValue("fps", 60);
        settings.sync();
        const QString app = QString::fromUtf8("--Desktop \"quotes\" 日本語 & literal");
        QVERIFY(HostResolution::save("other-host", QSize(1512, 1550)));
        QVERIFY(InstanceLauncher::openStream("other-host", app).isEmpty());
        QTRY_COMPARE(reports().size(), 2);
        QJsonObject second;
        for (const auto& report : reports()) {
            if (report.value("pid") != first.value("pid")) second = report;
        }
        QVERIFY(!second.isEmpty());
        QCOMPARE(second.value("fps").toInt(), 60);
        QVERIFY(second.value("profile") != first.value("profile"));
        const auto args = second.value("arguments").toArray();
        QCOMPARE(args.at(0).toString(), QString("stream"));
        QCOMPARE(args.at(args.size() - 2).toString(), QString("other-host"));
        QCOMPARE(args.last().toString(), app);
        QVERIFY(args.contains("--"));
        const auto resolutionOption = args.toVariantList().indexOf(QString("--resolution"));
        QVERIFY(resolutionOption >= 0);
        QCOMPARE(args.at(resolutionOption + 1).toString(), QString("1512x1550"));
        QVERIFY(args.contains("--no-quit-after"));
        QVERIFY(args.contains("--no-background-gamepad"));
        QCOMPARE(settings.value("fps").toInt(), 60);
        QCOMPARE(settings.value("quitAppAfter").toBool(), true);
    }

    void childSurvivesParentExit()
    {
        qputenv("MOONLIGHT_TEST_RELAY", "1");
        InstanceLauncher launcher;
        const auto launchError = launcher.openHost("relay-host", "Relay");
        QVERIFY2(launchError.isEmpty(), qPrintable(launchError));
        qunsetenv("MOONLIGHT_TEST_RELAY");
        QTRY_COMPARE(reports().size(), 1);
        const auto report = reports().first();
        QCOMPARE(report.value("arguments").toArray().at(report.value("arguments").toArray().size() - 2).toString(), QString("nested-host"));
        QCOMPARE(report.value("identity").toString(), QString("synthetic-pairing"));
        QVERIFY(QDir(report.value("profile").toString()).exists());
        QVERIFY(!report.value("parent_profile").toString().isEmpty());
        QTRY_VERIFY(!QDir(report.value("parent_profile").toString()).exists());
        QVERIFY(QDir(report.value("profile").toString()).exists());
    }
};

/** @brief Initialize synthetic identities for both QtTest and spawned probe processes. */
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("MoonlightInstanceTests");
    QCoreApplication::setOrganizationDomain("moonlight-instance-tests.example");
    QCoreApplication::setApplicationName("Launcher");
    if (qEnvironmentVariableIsSet("MOONLIGHT_INSTANCE_SOURCE")) return childMain();
    InstancesTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "instances.moc"
