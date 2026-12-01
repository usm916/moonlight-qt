#include "gui/hostfoldermodel.h"
#include "settings/hostresolution.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QtTest>
#include <memory>

/** @brief Deterministic source that can reorder, reset, and update hosts without networking. */
class Hosts : public QStandardItemModel
{
public:
    enum
    {
        Name = Qt::UserRole + 20,
        Uuid,
        Online,
        Paired,
        StatusUnknown,
        ServerSupported,
        Busy,
        Wakeable,
        Details,
        HostId,
        StreamResolution
    };
    Hosts()
    {
        setItemRoleNames({ { Name, "name" }, { Uuid, "uuid" }, { Online, "online" }, { Paired, "paired" },
            { StatusUnknown, "statusUnknown" }, { ServerSupported, "serverSupported" }, { Busy, "busy" },
            { Wakeable, "wakeable" }, { Details, "details" }, { HostId, "hostId" }, { StreamResolution, "streamResolution" } });
    }
    void add(QString uuid, QString name)
    {
        auto item = new QStandardItem;
        item->setData(uuid, Uuid);
        item->setData(uuid, HostId);
        item->setData(QSize(), StreamResolution);
        item->setData(name, Name);
        item->setData(true, Online);
        item->setData(true, Paired);
        item->setData(false, StatusUnknown);
        item->setData(true, ServerSupported);
        item->setData(false, Busy);
        item->setData(true, Wakeable);
        item->setData("Test PC", Details);
        appendRow(item);
    }
};

/** @brief No-network PC API for exercising the production QML. */
class UiHosts : public Hosts
{
    Q_OBJECT
public:
    static QString lastUuid;
    UiHosts()
    {
        add("A", "Alpha");
        add("B", "Beta");
        item(0)->setData(HostResolution::load("A"), StreamResolution);
        item(1)->setData(HostResolution::load("B"), StreamResolution);
    }
    static bool desktopFailure;
    Q_INVOKABLE void initialize(QObject*) { }
    Q_INVOKABLE QVariantList resolutionPresets() const { return {QSize(1280, 720), QSize(1920, 1080), QSize(1512, 1550), QSize(2560, 1440)}; }
    Q_INVOKABLE bool setStreamResolution(QString uuid, int width, int height) {
        const auto row = indexForUuid(uuid);
        if (row < 0 || !HostResolution::save(uuid, width == 0 && height == 0 ? QSize() : QSize(width, height))) return false;
        item(row)->setData(HostResolution::load(uuid), StreamResolution);
        return true;
    }
    Q_INVOKABLE QObject* createDesktopSession(int row) {
        if (row >= 0 && row < rowCount()) lastUuid = item(row)->data(Uuid).toString();
        if (desktopFailure) emit desktopLaunchFailed("Another app is running");
        return nullptr;
    }
    Q_INVOKABLE int indexForUuid(QString uuid) const
    {
        for (int i = 0; i < rowCount(); ++i) {
            if (item(i)->data(Uuid) == uuid) {
                return i;
            }
        }
        return -1;
    }
    Q_INVOKABLE void deleteComputer(int row)
    {
        if (row >= 0 && row < rowCount()) {
            lastUuid = item(row)->data(Uuid).toString();
            removeRow(row);
        }
    }
    Q_INVOKABLE void renameComputer(int row, QString name)
    {
        if (row >= 0 && row < rowCount()) {
            lastUuid = item(row)->data(Uuid).toString();
            item(row)->setData(name, Name);
        }
    }
    Q_INVOKABLE void wakeComputer(int) { }
    Q_INVOKABLE void testConnectionForComputer(int) { }
    Q_INVOKABLE QString generatePinString()
    {
        return "1234";
    }
    Q_INVOKABLE void pairComputer(int row, QString)
    {
        if (row >= 0 && row < rowCount()) {
            lastUuid = item(row)->data(Uuid).toString();
        }
    }
signals:
    void desktopLaunchFailed(QString message);
    void pairingCompleted(QVariant error);
    void connectionTestCompleted(int result, QString blockedPorts);
};
QString UiHosts::lastUuid;
bool UiHosts::desktopFailure = false;

/** @brief Capture the UUID selected by the production AppView without launching a stream. */
class UiApps : public QAbstractListModel
{
    Q_OBJECT
public:
    static QString selectedUuid;
    static bool found;
    static int launchedRow;
    static QString launchError;
    bool running = false;
    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : 1;
    }
    QHash<int, QByteArray> roleNames() const override
    {
        return {{Qt::UserRole, "name"}, {Qt::UserRole + 1, "running"}, {Qt::UserRole + 2, "boxart"},
                {Qt::UserRole + 3, "hidden"}, {Qt::UserRole + 4, "appid"},
                {Qt::UserRole + 5, "directLaunch"}, {Qt::UserRole + 6, "isAppCollectorGame"}};
    }
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() != 0) return {};
        switch (role) {
        case Qt::UserRole: return "Desktop";
        case Qt::UserRole + 1: return running;
        case Qt::UserRole + 2: return QUrl();
        case Qt::UserRole + 4: return 123;
        default: return false;
        }
    }
    Q_INVOKABLE int getRunningAppId() { return running ? 123 : 0; }
    Q_INVOKABLE QString launchAppInNewWindow(int row) { launchedRow = row; return launchError; }
    Q_INVOKABLE bool initializeByUuid(QObject*, QString uuid, bool)
    {
        selectedUuid = uuid;
        return found;
    }
    Q_INVOKABLE int getDirectLaunchAppIndex()
    {
        return -1;
    }
signals:
    void computerLost();
};
QString UiApps::selectedUuid;
bool UiApps::found = true;
int UiApps::launchedRow = -1;
QString UiApps::launchError;

/** @brief Isolated application singletons used by PcView, with discovery disabled. */
class UiServices : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int width READ defaultWidth CONSTANT)
    Q_PROPERTY(int height READ defaultHeight CONSTANT)
    Q_PROPERTY(bool enableMdns READ disabled CONSTANT)
    Q_PROPERTY(bool hasBrowser READ disabled CONSTANT)
public:
    int defaultWidth() const { return 1920; }
    int defaultHeight() const { return 1080; }
    bool disabled() const
    {
        return false;
    }
    Q_INVOKABLE QString openHost(QString uuid, QString) { lastHost = uuid; return launchError; }
    static QString lastHost;
    static QString launchError;
    Q_INVOKABLE int getConnectedGamepads()
    {
        return 0;
    }
signals:
    void computerAddCompleted(bool success, bool detectedPortBlocking);
};

QString UiServices::lastHost;
QString UiServices::launchError;

/** @brief Verify folder persistence, safe identity, model notifications, and registration isolation. */
class HostFoldersTest : public QObject
{
    Q_OBJECT
private:
    int role(const HostFolderModel& model, const char* name)
    {
        return model.roleNames().key(name, -1);
    }
    QString value(const HostFolderModel& model, int row, const char* name)
    {
        return model.data(model.index(row, 0), role(model, name)).toString();
    }

    /**
     * @brief Load the production PC view inside an isolated application window.
     * @param engine QML engine owning the test services.
     * @return Caller-owned window, or null if QML creation fails.
     */
    QObject* createPcViewWindow(QQmlEngine& engine)
    {
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import QtQuick.Controls
            import "../../app/gui" as Gui
            ApplicationWindow {
                id: window
                width: 1000; height: 700; visible: true
                property var view: stackView.currentItem
                StackView {
                    id: stackView
                    anchors.fill: parent
                    initialItem: Gui.PcView {}
                    Keys.onEscapePressed: {
                        if (depth > 1) pop()
                        else if (currentItem.canGoBack) currentItem.goBack()
                    }
                }
            }
        )",
            QUrl::fromLocalFile(QStringLiteral(MOONLIGHT_SOURCE_DIR "/tests/custom/hostfolders-ui.qml")));
        if (!component.isReady()) {
            qWarning() << component.errorString();
            return nullptr;
        }
        return component.create();
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("MoonlightFolderTests");
        QCoreApplication::setApplicationName("HostFolders");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QQuickStyle::setStyle("Material");
        qputenv("QT_QUICK_CONTROLS_MATERIAL_THEME", "Dark");
        qmlRegisterType<UiApps>("AppModel", 1, 0, "AppModel");
        qmlRegisterType<HostFolderModel>("HostFolderModel", 1, 0, "HostFolderModel");
        qmlRegisterType<UiHosts>("ComputerModel", 1, 0, "ComputerModel");
        for (const char* uri :
            { "ComputerManager", "StreamingPreferences", "SystemProperties", "SdlGamepadKeyNavigation", "InstanceLauncher" }) {
            qmlRegisterSingletonType<UiServices>(
                uri, 1, 0, uri, [](QQmlEngine*, QJSEngine*) -> QObject* { return new UiServices; });
        }
    }

    void productionPcViewDialogsAndIdentity()
    {
        QTemporaryDir dir;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        QQmlEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        std::unique_ptr<QObject> root(createPcViewWindow(engine));
        QVERIFY(root);
        auto window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto view = root->property("view").value<QObject*>();
        QVERIFY(view);
        QTRY_VERIFY(view->findChild<HostFolderModel*>("folderModel"));
        auto folders = view->findChild<HostFolderModel*>("folderModel");
        auto hosts = qobject_cast<UiHosts*>(folders->sourceModel());
        QVERIFY(hosts);
        QCOMPARE(folders->rowCount(), 2);
        auto nameDialog = view->findChild<QObject*>("folderNameDialog");
        QVERIFY(nameDialog);
        auto nameEdit = view->findChild<QObject*>("folderNameEdit");
        QVERIFY(nameEdit);
        QVERIFY(QMetaObject::invokeMethod(view, "newFolder"));
        QTRY_VERIFY(nameDialog->property("opened").toBool());
        nameEdit->setProperty("text", "Work");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(folders->rowCount(), 3);
        QTRY_VERIFY(!nameDialog->property("visible").toBool());
        auto folder = value(*folders, 0, "folderId");
        QVERIFY(!folder.isEmpty());
        // Exercise the real right-click menu and folder rename dialog.
        view->setProperty("currentIndex", 0);
        QVERIFY(QMetaObject::invokeMethod(view, "forceLayout"));
        QTRY_VERIFY(view->property("currentItem").value<QQuickItem*>());
        auto folderTile = view->property("currentItem").value<QQuickItem*>();
        QTRY_VERIFY(folderTile->property("pcContextMenu").value<QObject*>());
        auto menu = folderTile->property("pcContextMenu").value<QObject*>();
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, folderTile->mapToScene(QPointF(50, 50)).toPoint());
        QTRY_VERIFY(menu->property("opened").toBool());
        QObject* moveItem = nullptr;
        for (auto child : menu->findChildren<QObject*>()) {
            if (child->property("text").toString().startsWith("Move to Folder")) {
                moveItem = child;
            }
        }
        QVERIFY(moveItem);
        QCOMPARE(moveItem->property("text").toString(), QString("Move to Folder..."));
        QObject* renameItem = nullptr;
        for (auto child : menu->findChildren<QObject*>()) {
            if (child->property("text").toString() == "Rename Folder") {
                renameItem = child;
                break;
            }
        }
        QVERIFY(renameItem);
        QVERIFY(QMetaObject::invokeMethod(renameItem, "triggered"));
        QTRY_VERIFY(nameDialog->property("opened").toBool());
        nameEdit->setProperty("text", "Renamed Folder");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!nameDialog->property("visible").toBool());
        QCOMPARE(value(*folders, 0, "name"), "Renamed Folder");
        view->setProperty("currentIndex", 0);
        qobject_cast<QQuickItem*>(view)->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(folders->currentFolder(), folder);
        QCOMPARE(folders->rowCount(), 0);
        QVERIFY(view->property("canGoBack").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(folders->currentFolder(), QString());
        // Mouse entry and the same key events emitted by gamepad navigation.
        QVERIFY(QMetaObject::invokeMethod(view, "forceLayout"));
        QCoreApplication::processEvents();
        view->setProperty("currentIndex", 0);
        QTRY_VERIFY(view->property("currentItem").value<QQuickItem*>());
        auto tile = view->property("currentItem").value<QQuickItem*>();
        QCOMPARE(tile->objectName(), "folderTile");
        const auto point = tile->mapToScene(QPointF(50, 50)).toPoint();
        QTest::mouseMove(window, point);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_COMPARE(folders->currentFolder(), folder);
        QVERIFY(folders->goBack());
        auto moveDialog = view->findChild<QObject*>("movePcDialog");
        QVERIFY(moveDialog);
        auto destination = view->findChild<QObject*>("moveDestination");
        QVERIFY(destination);
        moveDialog->setProperty("pcUuid", "B");
        QVERIFY(QMetaObject::invokeMethod(moveDialog, "open"));
        QTRY_VERIFY(moveDialog->property("opened").toBool());
        destination->setProperty("currentIndex", 1);
        QVERIFY(QMetaObject::invokeMethod(moveDialog, "accept"));
        QTRY_COMPARE(folders->rowCount(), 2);
        QVERIFY(folders->openFolder(folder));
        QCOMPARE(value(*folders, 0, "uuid"), "B");
        view->setProperty("currentIndex", 0);
        qobject_cast<QQuickItem*>(view)->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(UiApps::selectedUuid, "B");
        QTRY_VERIFY(root->property("view").value<QObject*>() != view);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(root->property("view").value<QObject*>(), view);
        // A host vanishing during AppModel initialization must return to the PC view.
        UiApps::found = false;
        qobject_cast<QQuickItem*>(view)->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(root->property("view").value<QObject*>(), view);
        UiApps::found = true;
        // Pairing inside a folder also resolves the UUID instead of the visible row.
        hosts->item(hosts->indexForUuid("B"))->setData(false, Hosts::Paired);
        UiHosts::lastUuid.clear();
        qobject_cast<QQuickItem*>(view)->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        auto pairDialog = view->findChild<QObject*>("pairDialog");
        QVERIFY(pairDialog);
        QTRY_VERIFY(pairDialog->property("opened").toBool());
        QCOMPARE(UiHosts::lastUuid, "B");
        QVERIFY(QMetaObject::invokeMethod(pairDialog, "reject"));
        QTRY_VERIFY(!pairDialog->property("visible").toBool());
        hosts->item(hosts->indexForUuid("B"))->setData(true, Hosts::Paired);
        auto rename = view->findChild<QObject*>("renamePcDialog");
        QVERIFY(rename);
        auto pcEdit = view->findChild<QObject*>("editText");
        QVERIFY(pcEdit);
        rename->setProperty("pcUuid", "B");
        rename->setProperty("originalName", "Beta");
        QVERIFY(QMetaObject::invokeMethod(rename, "open"));
        QTRY_VERIFY(rename->property("opened").toBool());
        auto b = hosts->takeRow(1);
        hosts->insertRow(0, b);
        pcEdit->setProperty("text", "Changed");
        QVERIFY(QMetaObject::invokeMethod(rename, "accept"));
        QCOMPARE(UiHosts::lastUuid, "B");
        QCOMPARE(value(*folders, 0, "name"), "Changed");
        QVERIFY(folders->goBack());
        view->setProperty("currentIndex", 0);
        qobject_cast<QQuickItem*>(view)->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Delete);
        auto removeFolder = view->findChild<QObject*>("deleteFolderDialog");
        QVERIFY(removeFolder);
        QCOMPARE(removeFolder->property("folderId").toString(), folder);
        QTRY_VERIFY(removeFolder->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(removeFolder, "accept"));
        QCOMPARE(folders->currentFolder(), QString());
        QCOMPARE(hosts->rowCount(), 2);
        auto removePc = view->findChild<QObject*>("deletePcDialog");
        QVERIFY(removePc);
        removePc->setProperty("pcUuid", "B");
        QVERIFY(QMetaObject::invokeMethod(removePc, "open"));
        QTRY_VERIFY(removePc->property("opened").toBool());
        hosts->removeRow(hosts->indexForUuid("B"));
        UiHosts::lastUuid.clear();
        QVERIFY(QMetaObject::invokeMethod(removePc, "accept"));
        QCOMPARE(hosts->rowCount(), 1);
        QVERIFY(UiHosts::lastUuid.isEmpty());
        QCOMPARE(hosts->item(0)->data(Hosts::Uuid).toString(), "A");
        QCoreApplication::processEvents();
        QStringList messages;
        for (const auto& args : warnings) {
            for (const auto& warning : qvariant_cast<QList<QQmlError>>(args[0])) {
                messages.append(warning.toString());
            }
        }
        QVERIFY2(messages.isEmpty(), qPrintable(messages.join('\n')));
    }

    /** @brief Verify real PC/app menu dispatch, eligibility, resume labels, and error dialogs. */
    void productionNewWindowMenus()
    {
        QTemporaryDir dir;
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        QQmlEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        std::unique_ptr<QObject> root(createPcViewWindow(engine));
        QVERIFY(root);
        auto window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto view = root->property("view").value<QObject*>();
        view->setProperty("currentIndex", 0);
        QVERIFY(QMetaObject::invokeMethod(view, "forceLayout"));
        QTRY_VERIFY(view->property("currentItem").value<QQuickItem*>());
        auto tile = view->property("currentItem").value<QQuickItem*>();
        QTRY_VERIFY(tile->property("pcContextMenu").value<QObject*>());
        auto menu = tile->property("pcContextMenu").value<QObject*>();
        auto item = menu->findChild<QObject*>("openHostInNewWindow");
        QVERIFY(item);
        QVERIFY(QMetaObject::invokeMethod(menu, "open"));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(item->property("visible").toBool());
        UiServices::lastHost.clear();
        QVERIFY(QMetaObject::invokeMethod(item, "triggered"));
        QCOMPARE(UiServices::lastHost, QString("A"));
        QCOMPARE(root->property("view").value<QObject*>(), view);
        auto folders = view->findChild<HostFolderModel*>("folderModel");
        auto hosts = qobject_cast<UiHosts*>(folders->sourceModel());
        QVERIFY(hosts);
        hosts->item(0)->setData(false, Hosts::Paired);
        QTRY_VERIFY(!item->property("visible").toBool());
        hosts->item(0)->setData(true, Hosts::Paired);
        QTRY_VERIFY(item->property("visible").toBool());
        // The app menu dispatches the selected app without replacing the browser view.
        QVERIFY(QMetaObject::invokeMethod(view, "openApps", Q_ARG(QVariant, "A"),
                                          Q_ARG(QVariant, "Alpha"), Q_ARG(QVariant, false)));
        QTRY_VERIFY(root->property("view").value<QObject*>() != view);
        auto appsView = root->property("view").value<QObject*>();
        appsView->setProperty("currentIndex", 0);
        QVERIFY(QMetaObject::invokeMethod(appsView, "forceLayout"));
        QTRY_VERIFY(appsView->property("currentItem").value<QQuickItem*>());
        auto appTile = appsView->property("currentItem").value<QQuickItem*>();
        QTRY_VERIFY(appTile->property("appContextMenu").value<QObject*>());
        auto appMenu = appTile->property("appContextMenu").value<QObject*>();
        auto appItem = appMenu->findChild<QObject*>("launchAppInNewWindow");
        QVERIFY(appItem);
        QCOMPARE(appItem->property("text").toString(), QString("Launch in New Window"));
        UiApps::launchedRow = -1;
        QVERIFY(QMetaObject::invokeMethod(appMenu, "open"));
        QVERIFY(QMetaObject::invokeMethod(appItem, "triggered"));
        QCOMPARE(UiApps::launchedRow, 0);
        QCOMPARE(root->property("view").value<QObject*>(), appsView);
        auto apps = qobject_cast<UiApps*>(appsView->property("appModel").value<QObject*>());
        QVERIFY(apps);
        apps->running = true;
        emit apps->dataChanged(apps->index(0, 0), apps->index(0, 0));
        QTRY_COMPARE(appItem->property("text").toString(), QString("Resume in New Window"));
        UiApps::launchError = "Synthetic process creation failure";
        QVERIFY(QMetaObject::invokeMethod(appMenu, "open"));
        QVERIFY(QMetaObject::invokeMethod(appItem, "triggered"));
        auto error = appsView->findChild<QObject*>("instanceErrorDialog");
        QVERIFY(error);
        QTRY_VERIFY(error->property("opened").toBool());
        QCOMPARE(error->property("text").toString(), UiApps::launchError);
        UiApps::launchError.clear();
        QVERIFY(warnings.isEmpty());
    }

    /** @brief Exercise incoming PC resolution controls inside folders without changing pairing/global settings. */
    void productionPcListResolutionAndDesktop()
    {
        QTemporaryDir dir;
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        QSettings original;
        original.setValue("uniqueid", "paired-test-client");
        original.setValue("certificate", "synthetic-certificate");
        original.setValue("width", 1920);
        original.setValue("height", 1080);
        QQmlEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        std::unique_ptr<QObject> root(createPcViewWindow(engine));
        QVERIFY(root);
        auto window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto view = root->property("view").value<QObject*>();
        view->setProperty("currentIndex", 0);
        QVERIFY(QMetaObject::invokeMethod(view, "forceLayout"));
        QTRY_VERIFY(view->property("currentItem").value<QQuickItem*>());
        auto row = view->property("currentItem").value<QQuickItem*>();
        auto combo = row->findChild<QObject*>("hostResolutionCombo");
        QVERIFY(combo);
        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, 3)));
        QTRY_COMPARE(HostResolution::load("A"), QSize(1512, 1550));
        QVERIFY(!HostResolution::load("B").isValid());
        auto folders = view->findChild<HostFolderModel*>("folderModel");
        QVERIFY(folders);
        const auto folder = folders->createFolder("Work");
        QVERIFY(folders->moveComputer("B", folder));
        QVERIFY(folders->openFolder(folder));
        QCOMPARE(folders->rowCount(), 1);
        view->setProperty("currentIndex", 0);
        QVERIFY(QMetaObject::invokeMethod(view, "forceLayout"));
        QTRY_VERIFY(view->property("currentItem").value<QQuickItem*>());
        row = view->property("currentItem").value<QQuickItem*>();
        QTRY_COMPARE(row->property("hostId").toString(), QString("B"));
        combo = row->findChild<QObject*>("hostResolutionCombo");
        QVERIFY(combo);
        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, combo->property("count").toInt() - 1)));
        auto dialog = view->findChild<QObject*>("customResolutionDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto width = dialog->findChild<QObject*>("resolutionWidth");
        auto height = dialog->findChild<QObject*>("resolutionHeight");
        QVERIFY(width);
        QVERIFY(height);
        QCOMPARE(width->property("text").toString(), QString("1920"));
        width->setProperty("text", "255");
        QVERIFY(!width->property("acceptableInput").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(dialog->property("opened").toBool());
        QVERIFY(!HostResolution::load("B").isValid());
        width->setProperty("text", "1920");
        height->setProperty("text", "1200");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(HostResolution::load("B"), QSize(1920, 1200));
        QCOMPARE(HostResolution::load("A"), QSize(1512, 1550));
        auto desktop = row->findChild<QObject*>("launchDesktopButton");
        QVERIFY(desktop);
        QVERIFY(desktop->property("enabled").toBool());
        UiHosts::lastUuid.clear();
        UiHosts::desktopFailure = true;
        QVERIFY(QMetaObject::invokeMethod(desktop, "clicked"));
        UiHosts::desktopFailure = false;
        QCOMPARE(UiHosts::lastUuid, QString("B"));
        auto error = view->findChild<QObject*>("pcErrorDialog");
        QVERIFY(error);
        QTRY_VERIFY(error->property("opened").toBool());
        QCOMPARE(error->property("text").toString(), QString("Another app is running"));
        auto source = qobject_cast<UiHosts*>(folders->sourceModel());
        source->item(source->indexForUuid("B"))->setData(false, Hosts::Paired);
        QTRY_VERIFY(!desktop->property("enabled").toBool());
        QCOMPARE(original.value("uniqueid").toString(), QString("paired-test-client"));
        QCOMPARE(original.value("certificate").toString(), QString("synthetic-certificate"));
        QCOMPARE(original.value("width").toInt(), 1920);
        QCOMPARE(original.value("height").toInt(), 1080);
        QVERIFY(warnings.isEmpty());
    }

    /** @brief Include a narrow window in the row/control layout regression. */
    void pcListRowGeometry_data()
    {
        QTest::addColumn<int>("windowWidth");
        QTest::newRow("desktop") << 1000;
        QTest::newRow("medium") << 640;
        QTest::newRow("narrow") << 320;
    }

    /** @brief Keep the incoming row controls and custom dimensions inside their visible surfaces. */
    void pcListRowGeometry()
    {
        QFETCH(int, windowWidth);
        QTemporaryDir dir;
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        QQmlEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        std::unique_ptr<QObject> root(createPcViewWindow(engine));
        QVERIFY(root);
        auto window = qobject_cast<QQuickWindow*>(root.get());
        window->setWidth(windowWidth);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto view = root->property("view").value<QObject*>();
        view->setProperty("currentIndex", 0);
        QVERIFY(QMetaObject::invokeMethod(view, "forceLayout"));
        QTRY_VERIFY(view->property("currentItem").value<QQuickItem*>());
        auto row = view->property("currentItem").value<QQuickItem*>();
        QTRY_VERIFY(row->width() > 0);
        QVERIFY(row->height() < 160);
        auto combo = row->findChild<QQuickItem*>("hostResolutionCombo");
        auto desktop = row->findChild<QQuickItem*>("launchDesktopButton");
        QVERIFY(combo);
        QVERIFY(desktop);
        QTRY_VERIFY(desktop->width() > 0);
        QCoreApplication::processEvents();
        for (auto control : {combo, desktop}) {
            const auto rect = control->mapRectToItem(row, control->boundingRect());
            QVERIFY2(rect.left() >= -1 && rect.right() <= row->width() + 1,
                     qPrintable(QString("Control ends at %1 in row %2").arg(rect.right()).arg(row->width())));
        }
        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, combo->property("count").toInt() - 1)));
        auto dialog = view->findChild<QObject*>("customResolutionDialog");
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto content = qvariant_cast<QQuickItem*>(dialog->property("contentItem"));
        QVERIFY(content);
        const auto dialogRect = content->mapRectToScene(content->boundingRect());
        QVERIFY(dialogRect.left() >= -1);
        QVERIFY(dialogRect.right() <= windowWidth + 1);
        QVERIFY(warnings.isEmpty());
    }

    /** @brief Exercise dialog sizing across window sizes and enlarged UI fonts. */
    void folderDialogGeometry_data()
    {
        QTest::addColumn<int>("windowWidth");
        QTest::addColumn<int>("fontSize");
        QTest::newRow("desktop") << 1000 << 16;
        QTest::newRow("narrow") << 320 << 16;
        QTest::newRow("large-font") << 640 << 28;
    }

    /** @brief Ensure real dialog content and popups remain within their visible surfaces. */
    void folderDialogGeometry()
    {
        QFETCH(int, windowWidth);
        QFETCH(int, fontSize);
        QTemporaryDir dir;
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        QQmlEngine engine;
        std::unique_ptr<QObject> root(createPcViewWindow(engine));
        QVERIFY(root);
        auto window = qobject_cast<QQuickWindow*>(root.get());
        QVERIFY(window);
        window->setWidth(windowWidth);
        auto view = root->property("view").value<QObject*>();
        QVERIFY(view);
        auto folders = view->findChild<HostFolderModel*>("folderModel");
        QVERIFY(folders);
        QVERIFY(!folders->createFolder(QString(90, 'W')).isEmpty());
        auto move = view->findChild<QObject*>("movePcDialog");
        auto combo = view->findChild<QQuickItem*>("moveDestination");
        QVERIFY(move);
        QVERIFY(combo);
        QFont font = move->property("font").value<QFont>();
        font.setPixelSize(fontSize);
        move->setProperty("font", font);
        QVERIFY(QMetaObject::invokeMethod(move, "open"));
        QTRY_VERIFY(move->property("opened").toBool());
        const qreal dialogWidth = move->property("width").toReal();
        const qreal availableWidth = move->property("availableWidth").toReal();
        QVERIFY2(combo->width() <= availableWidth + 1,
            qPrintable(
                QString("Combo width %1 exceeds dialog content width %2").arg(combo->width()).arg(availableWidth)));
        QVERIFY(dialogWidth <= window->width() - 16);
        QVERIFY(move->property("x").toReal() >= 0);
        QVERIFY(move->property("x").toReal() + dialogWidth <= window->width());
        QVERIFY(combo->mapToScene(QPointF(0, 0)).x() >= 0);
        QVERIFY(combo->mapToScene(QPointF(combo->width(), 0)).x() <= window->width());
        const auto snapshotDir = qEnvironmentVariable("MOONLIGHT_UI_SNAPSHOT_DIR");
        if (!snapshotDir.isEmpty()) {
            window->update();
            QTest::qWait(100);
            QVERIFY(window->grabWindow().save(
                QDir(snapshotDir).filePath(QString("move-%1-%2.png").arg(windowWidth).arg(fontSize))));
        }
        QVERIFY(QMetaObject::invokeMethod(combo, "incrementCurrentIndex"));
        QCOMPARE(combo->property("currentIndex").toInt(), 1);
        QVERIFY(combo->property("currentText").toString().startsWith('W'));
        QVERIFY(QMetaObject::invokeMethod(move, "reject"));
        QTRY_VERIFY(!move->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(view, "newFolder"));
        auto nameDialog = view->findChild<QObject*>("folderNameDialog");
        auto nameEdit = view->findChild<QQuickItem*>("folderNameEdit");
        QVERIFY(nameDialog);
        QVERIFY(nameEdit);
        nameDialog->setProperty("font", font);
        QTRY_VERIFY(nameDialog->property("opened").toBool());
        QVERIFY(nameDialog->property("width").toReal() <= window->width() - 16);
        QVERIFY(nameEdit->width() <= nameDialog->property("availableWidth").toReal() + 1);
        QVERIFY(nameDialog->property("x").toReal() >= 0);
        QVERIFY(nameEdit->mapToScene(QPointF(nameEdit->width(), 0)).x() <= window->width());
        if (!snapshotDir.isEmpty()) {
            window->update();
            QTest::qWait(100);
            QVERIFY(window->grabWindow().save(
                QDir(snapshotDir).filePath(QString("name-%1-%2.png").arg(windowWidth).arg(fontSize))));
        }
        QVERIFY(QMetaObject::invokeMethod(nameDialog, "reject"));
        QTRY_VERIFY(!nameDialog->property("visible").toBool());
        auto network = view->findChild<QObject*>("testConnectionDialog");
        QVERIFY(network);
        QVERIFY(QMetaObject::invokeMethod(network, "open"));
        QVERIFY(network->property("text").toString().endsWith(
            QString::fromUtf8("This may take a few seconds\xe2\x80\xa6")));
        QVERIFY(QMetaObject::invokeMethod(network, "reject"));
    }

    void legacySettingsAndOrdering()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("test.ini"), QSettings::IniFormat);
        settings.setValue("hosts/size", 2);
        settings.setValue("hosts/1/uuid", "A");
        settings.setValue("certificate", "untouched");
        Hosts hosts;
        hosts.add("A", "Zulu");
        hosts.add("B", "Alpha");
        HostFolderModel model(&settings, nullptr);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setSourceModel(&hosts);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(value(model, 0, "uuid"), "A");
        auto z = model.createFolder(" Zebra ");
        auto a = model.createFolder("Apple");
        QVERIFY(!z.isEmpty());
        QVERIFY(!a.isEmpty());
        QCOMPARE(value(model, 0, "name"), "Apple");
        QCOMPARE(value(model, 1, "name"), "Zebra");
        QVERIFY(model.data(model.index(0, 0), role(model, "isFolder")).toBool());
        QVERIFY(!model.data(model.index(2, 0), role(model, "isFolder")).toBool());
        QCOMPARE(model.rowCount(model.index(0, 0)), 0);
        QVERIFY(!model.data(QModelIndex(), role(model, "name")).isValid());
        QVERIFY(!model.data(model.index(0, 0), -123).toString().size());
        QVERIFY(!model.goBack());
        QVERIFY(!model.openFolder("missing"));
        QVERIFY(model.renameFolder(z, "aardvark"));
        QCOMPARE(value(model, 0, "name"), "aardvark");
        QCOMPARE(settings.value("hosts/size").toInt(), 2);
        QCOMPARE(settings.value("hosts/1/uuid").toString(), "A");
        QCOMPARE(settings.value("certificate").toString(), "untouched");
    }

    void validatesNamesAndTargets()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("test.ini"), QSettings::IniFormat);
        Hosts hosts;
        hosts.add("A", "PC");
        HostFolderModel model(&settings, nullptr);
        model.setSourceModel(&hosts);
        auto a = model.createFolder("Work");
        for (const QString& name : { QString(), QString("  "), QString("work"), QString("."), QString(".."),
                 QString("a/b"), QString("a\\b") }) {
            QVERIFY(model.createFolder(name).isEmpty());
        }
        QVERIFY(!model.validName("fine", "missing"));
        QVERIFY(!model.renameFolder("missing", "name"));
        QVERIFY(!model.deleteFolder(""));
        QVERIFY(!model.deleteFolder("missing"));
        QVERIFY(!model.moveComputer("missing", a));
        QVERIFY(!model.moveComputer("A", "missing"));
        QVERIFY(!model.moveComputer("", a));
        QVERIFY(model.openFolder(a));
        auto b = model.createFolder("Work");
        QVERIFY(!b.isEmpty());
        QVERIFY(model.renameFolder(b, "Work"));
        QVERIFY(model.openFolder(""));
        auto c = model.createFolder("Other");
        QVERIFY(!model.renameFolder(c, "WORK"));
        QVERIFY(!model.renameFolder(c, " "));
        QVERIFY(model.openFolder(a));
        QVERIFY(model.openFolder(b));
        QCOMPARE(model.currentPath(), "Work / Work");
        QVERIFY(model.goBack());
        QCOMPARE(model.currentFolder(), a);
        QVERIFY(model.goBack());
        QCOMPARE(model.currentFolder(), QString());
        QVERIFY(!model.goBack());
    }

    void persistenceAndUuidSurviveSourceChanges()
    {
        QTemporaryDir dir;
        const auto file = dir.filePath("test.ini");
        Hosts hosts;
        hosts.add("A", "First");
        hosts.add("B", "Second");
        QString folder;
        {
            QSettings settings(file, QSettings::IniFormat);
            HostFolderModel model(&settings, nullptr);
            model.setSourceModel(&hosts);
            folder = model.createFolder("Gaming");
            QVERIFY(model.moveComputer("B", folder));
            QCOMPARE(model.rowCount(), 2);
            QVERIFY(model.openFolder(folder));
            QCOMPARE(value(model, 0, "uuid"), "B");
            QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
            QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
            hosts.item(1)->setData("Renamed", Hosts::Name);
            QCOMPARE(reset.count(), 0);
            QVERIFY(changed.count() > 0);
            QCOMPARE(value(model, 0, "name"), "Renamed");
            hosts.sort(0, Qt::DescendingOrder);
            auto b = hosts.takeRow(1);
            hosts.insertRow(0, b);
            QCOMPARE(value(model, 0, "uuid"), "B");
            QCOMPARE(value(model, 0, "name"), "Renamed");
            hosts.clear();
            QCOMPARE(model.rowCount(), 0);
            hosts.setItemRoleNames({ { Hosts::Name, "name" }, { Hosts::Uuid, "uuid" }, { Hosts::Online, "online" },
                { Hosts::Paired, "paired" } });
            hosts.add("B", "Reappeared");
            hosts.add("C", "New");
            QCOMPARE(model.rowCount(), 1);
            QCOMPARE(value(model, 0, "uuid"), "B");
        }
        QSettings settings(file, QSettings::IniFormat);
        HostFolderModel restored(&settings, nullptr);
        restored.setSourceModel(&hosts);
        QCOMPARE(restored.currentFolder(), folder);
        QCOMPARE(restored.rowCount(), 1);
        QVERIFY(restored.openFolder(folder));
        QCOMPARE(value(restored, 0, "uuid"), "B");
        QVERIFY(restored.moveComputer("B", ""));
        QCOMPARE(restored.rowCount(), 0);
        QVERIFY(restored.goBack());
        QCOMPARE(restored.rowCount(), 3);
    }

    /** @brief Persist navigation alone, including nested locations, renamed paths, and returning to root. */
    void restoresLastOpenFolder()
    {
        QTemporaryDir dir;
        const auto file = dir.filePath("test.ini");
        QString parent, child;
        {
            QSettings settings(file, QSettings::IniFormat);
            settings.setValue("hosts/pairing", "unchanged");
            HostFolderModel model(&settings, nullptr);
            parent = model.createFolder("Parent");
            QVERIFY(model.openFolder(parent));
            child = model.createFolder("Child");
            QVERIFY(model.openFolder(""));
            QVERIFY(model.openFolder(child));
            QVERIFY(!model.openFolder("missing"));
        }
        {
            QSettings settings(file, QSettings::IniFormat);
            HostFolderModel model(&settings, nullptr);
            QCOMPARE(model.currentFolder(), child);
            QCOMPARE(model.currentPath(), "Parent / Child");
            QVERIFY(model.renameFolder(parent, "Renamed"));
            QVERIFY(model.openFolder(child));
        }
        {
            QSettings settings(file, QSettings::IniFormat);
            HostFolderModel model(&settings, nullptr);
            QCOMPARE(model.currentFolder(), child);
            QCOMPARE(model.currentPath(), "Renamed / Child");
            QVERIFY(model.goBack());
        }
        {
            QSettings settings(file, QSettings::IniFormat);
            HostFolderModel model(&settings, nullptr);
            QCOMPARE(model.currentFolder(), parent);
            QVERIFY(model.deleteFolder(parent));
            QCOMPARE(model.currentFolder(), QString());
        }
        {
            QSettings settings(file, QSettings::IniFormat);
            HostFolderModel model(&settings, nullptr);
            QCOMPARE(model.currentFolder(), QString());
            QVERIFY(model.openFolder(child));
        }
        {
            QSettings settings(file, QSettings::IniFormat);
            HostFolderModel model(&settings, nullptr);
            QCOMPARE(model.currentFolder(), child);
            QCOMPARE(model.currentPath(), "Child");
            QVERIFY(model.openFolder(""));
            QCOMPARE(settings.value("hosts/pairing").toString(), "unchanged");
        }
        QSettings settings(file, QSettings::IniFormat);
        HostFolderModel model(&settings, nullptr);
        QCOMPARE(model.currentFolder(), QString());
    }

    /** @brief Cover old settings, valid locations, deleted folders, and malformed saved locations. */
    void savedLocationValidation_data()
    {
        QTest::addColumn<QVariant>("saved");
        QTest::addColumn<QString>("expected");
        QTest::newRow("legacy") << QVariant() << QString();
        QTest::newRow("root") << QVariant("") << QString();
        QTest::newRow("existing") << QVariant("a") << QString("a");
        QTest::newRow("deleted") << QVariant("missing") << QString();
        QTest::newRow("malformed") << QVariant(123) << QString();
    }

    /** @brief Restore only an existing folder ID and leave unrelated settings untouched. */
    void savedLocationValidation()
    {
        QFETCH(QVariant, saved);
        QFETCH(QString, expected);
        QTemporaryDir dir;
        QSettings settings(dir.filePath("test.ini"), QSettings::IniFormat);
        QJsonObject root { { "folders",
            QJsonArray { QJsonObject { { "id", "a" }, { "parent", "" }, { "name", "Folder" } } } } };
        if (saved.isValid()) {
            root.insert("currentFolder", QJsonValue::fromVariant(saved));
        }
        const auto bytes = QJsonDocument(root).toJson();
        settings.setValue("hostFolders/v1", bytes);
        settings.setValue("hosts/pairing", "unchanged");
        HostFolderModel model(&settings, nullptr);
        QCOMPARE(model.currentFolder(), expected);
        QCOMPARE(model.currentPath(), expected.isEmpty() ? QString() : QString("Folder"));
        QCOMPARE(settings.value("hostFolders/v1").toByteArray(), bytes);
        QCOMPARE(settings.value("hosts/pairing").toString(), "unchanged");
    }

    /** @brief Recreating the production PC screen restores its folder, title, and back navigation. */
    void productionPcViewRestoresLocation()
    {
        QTemporaryDir dir;
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        QString folder;
        {
            QQmlEngine engine;
            std::unique_ptr<QObject> window(createPcViewWindow(engine));
            QVERIFY(window);
            auto view = window->property("view").value<QObject*>();
            auto model = view->findChild<HostFolderModel*>("folderModel");
            QVERIFY(model);
            folder = model->createFolder("Saved location");
            QVERIFY(model->openFolder(folder));
        }
        {
            QQmlEngine engine;
            std::unique_ptr<QObject> window(createPcViewWindow(engine));
            QVERIFY(window);
            auto view = window->property("view").value<QObject*>();
            auto model = view->findChild<HostFolderModel*>("folderModel");
            QVERIFY(model);
            QCOMPARE(model->currentFolder(), folder);
            QCOMPARE(view->objectName(), "Computers / Saved location");
            QVERIFY(view->property("canGoBack").toBool());
            QVERIFY(QMetaObject::invokeMethod(view, "goBack"));
            QCOMPARE(model->currentFolder(), QString());
        }
        QQmlEngine engine;
        std::unique_ptr<QObject> window(createPcViewWindow(engine));
        QVERIFY(window);
        auto view = window->property("view").value<QObject*>();
        QVERIFY(!view->property("canGoBack").toBool());
        QCOMPARE(view->objectName(), "Computers");
    }

    void deleteLiftsChildrenAndPreservesPairing()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("test.ini"), QSettings::IniFormat);
        settings.setValue("hosts/pairing", QByteArray("unchanged"));
        Hosts hosts;
        hosts.add("A", "PC");
        hosts.add("B", "PC2");
        HostFolderModel model(&settings, nullptr);
        model.setSourceModel(&hosts);
        auto parent = model.createFolder("Parent");
        QVERIFY(model.openFolder(parent));
        auto sibling = model.createFolder("Same");
        auto target = model.createFolder("Target");
        QVERIFY(model.openFolder(target));
        auto child = model.createFolder("Same");
        QVERIFY(model.moveComputer("A", target));
        QVERIFY(model.moveComputer("B", child));
        QVERIFY(model.deleteFolder(target));
        QCOMPARE(model.currentFolder(), parent);
        QCOMPARE(model.rowCount(), 3);
        QVERIFY(model.openFolder(child));
        QCOMPARE(model.currentPath(), "Parent / Same (2)");
        QCOMPARE(value(model, 0, "uuid"), "B");
        QVERIFY(model.renameFolder(parent, "Renamed"));
        QCOMPARE(model.currentPath(), "Renamed / Same (2)");
        QVERIFY(model.deleteFolder(parent));
        QCOMPARE(model.currentPath(), "Same (2)");
        QVERIFY(model.openFolder(""));
        QCOMPARE(model.rowCount(), 3);
        QVERIFY(model.openFolder(child));
        QVERIFY(model.deleteFolder(child));
        QCOMPARE(model.currentFolder(), QString());
        QCOMPARE(model.rowCount(), 3);
        QVERIFY(model.openFolder(sibling));
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(hosts.rowCount(), 2);
        QVERIFY(hosts.item(0)->data(Hosts::Paired).toBool());
        QCOMPARE(settings.value("hosts/pairing").toByteArray(), QByteArray("unchanged"));
    }

    void saveFailureAndMissingSourceRole()
    {
        QTemporaryDir dir;
        QSettings settings(dir.path(), QSettings::IniFormat);
        HostFolderModel model(&settings, nullptr);
        QSignalSpy failure(&model, &HostFolderModel::saveFailed);
        QVERIFY(!model.createFolder("Unsaved").isEmpty());
        QCOMPARE(failure.count(), 1);
        QStandardItemModel noUuid;
        noUuid.appendRow(new QStandardItem("No UUID role"));
        model.setSourceModel(&noUuid);
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(!model.moveComputer("A", ""));
        model.setSourceModel(nullptr);
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(!model.data(noUuid.index(0, 0), role(model, "name")).isValid());
    }

    void corruptSettingsAndSourceLifetime()
    {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("test.ini"), QSettings::IniFormat);
        settings.setValue("hostFolders/v1", "invalid json");
        {
            HostFolderModel model(&settings, nullptr);
            QCOMPARE(model.rowCount(), 0);
        }
        QJsonArray folders { QJsonObject { { "id", "a" }, { "parent", "b" }, { "name", "A" } },
            QJsonObject { { "id", "b" }, { "parent", "a" }, { "name", "B" } },
            QJsonObject { { "id", "c" }, { "parent", "missing" }, { "name", "C" } },
            QJsonObject { { "id", "c" }, { "name", "Duplicate ID" } },
            QJsonObject { { "id", "" }, { "name", "No ID" } }, QJsonObject { { "id", "blank" }, { "name", "  " } } };
        settings.setValue("hostFolders/v1",
            QJsonDocument(
                QJsonObject { { "folders", folders }, { "hosts", QJsonObject { { "A", "missing" }, { "B", "a" } } } })
                .toJson());
        HostFolderModel model(&settings, nullptr);
        auto hosts = new Hosts;
        hosts->add("A", "PC");
        hosts->add("B", "PC2");
        model.setSourceModel(hosts);
        model.setSourceModel(hosts);
        QCOMPARE(model.rowCount(), 3);
        QVERIFY(model.openFolder("a"));
        QCOMPARE(model.currentPath(), "A");
        QVERIFY(model.openFolder("b"));
        QCOMPARE(model.currentPath(), "A / B");
        QVERIFY(model.openFolder("c"));
        QCOMPARE(model.currentPath(), "C");
        QVERIFY(model.openFolder("a"));
        QCOMPARE(value(model, 1, "uuid"), "B");
        delete hosts;
        QCOMPARE(model.rowCount(), 1);
        model.setSourceModel(nullptr);
        Hosts replacement;
        replacement.add("B", "Replacement");
        model.setSourceModel(&replacement);
        QCOMPARE(value(model, 1, "name"), "Replacement");
        QVERIFY(model.data(model.index(1, 0), role(model, "online")).toBool());
        QVERIFY(!model.data(model.index(1, 0), -123).isValid());
        QCOMPARE(model.destinations().size(), 4);
    }
};

QTEST_MAIN(HostFoldersTest)
#include "hostfolders.moc"
