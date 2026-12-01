#include "computermodel.h"
#include "settings/hostresolution.h"

#include <QThreadPool>

ComputerModel::ComputerModel(QObject* object)
    : QAbstractListModel(object) {}

void ComputerModel::initialize(ComputerManager* computerManager)
{
    m_ComputerManager = computerManager;
    connect(m_ComputerManager, &ComputerManager::computerStateChanged,
            this, &ComputerModel::handleComputerStateChanged);
    connect(m_ComputerManager, &ComputerManager::pairingCompleted,
            this, &ComputerModel::handlePairingCompleted);

    m_Computers = m_ComputerManager->getComputers();
}

QVariant ComputerModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_Computers.count()) {
        return QVariant();
    }

    Q_ASSERT(index.row() < m_Computers.count());

    NvComputer* computer = m_Computers[index.row()];
    QReadLocker lock(&computer->lock);

    switch (role) {
    case UuidRole:
        return computer->uuid;
    case NameRole:
        return computer->name;
    case OnlineRole:
        return computer->state == NvComputer::CS_ONLINE;
    case PairedRole:
        return computer->pairState == NvComputer::PS_PAIRED;
    case BusyRole:
        return computer->currentGameId != 0;
    case WakeableRole:
        return !computer->macAddress.isEmpty();
    case StatusUnknownRole:
        return computer->state == NvComputer::CS_UNKNOWN;
    case ServerSupportedRole:
        return computer->isSupportedServerVersion;
    case HostIdRole:
        return computer->uuid;
    case StreamResolutionRole:
        return HostResolution::load(computer->uuid);
    case DetailsRole: {
        QString state, pairState;

        switch (computer->state) {
        case NvComputer::CS_ONLINE:
            state = tr("Online");
            break;
        case NvComputer::CS_OFFLINE:
            state = tr("Offline");
            break;
        default:
            state = tr("Unknown");
            break;
        }

        switch (computer->pairState) {
        case NvComputer::PS_PAIRED:
            pairState = tr("Paired");
            break;
        case NvComputer::PS_NOT_PAIRED:
            pairState = tr("Unpaired");
            break;
        default:
            pairState = tr("Unknown");
            break;
        }

        return tr("Name: %1").arg(computer->name) + '\n' +
               tr("Status: %1").arg(state) + '\n' +
               tr("Active Address: %1").arg(computer->activeAddress.toString()) + '\n' +
               tr("UUID: %1").arg(computer->uuid) + '\n' +
               tr("Local Address: %1").arg(computer->localAddress.toString()) + '\n' +
               tr("Remote Address: %1").arg(computer->remoteAddress.toString()) + '\n' +
               tr("IPv6 Address: %1").arg(computer->ipv6Address.toString()) + '\n' +
               tr("Manual Address: %1").arg(computer->manualAddress.toString()) + '\n' +
               tr("MAC Address: %1").arg(computer->macAddress.isEmpty() ? tr("Unknown") : QString(computer->macAddress.toHex(':'))) + '\n' +
               tr("Pair State: %1").arg(pairState) + '\n' +
               tr("Running Game ID: %1").arg(computer->state == NvComputer::CS_ONLINE ? QString::number(computer->currentGameId) : tr("Unknown")) + '\n' +
               tr("HTTPS Port: %1").arg(computer->state == NvComputer::CS_ONLINE ? QString::number(computer->activeHttpsPort) : tr("Unknown"));
    }
    default:
        return QVariant();
    }
}

int ComputerModel::rowCount(const QModelIndex& parent) const
{
    // We should not return a count for valid index values,
    // only the parent (which will not have a "valid" index).
    if (parent.isValid()) {
        return 0;
    }

    return m_Computers.count();
}

QHash<int, QByteArray> ComputerModel::roleNames() const
{
    QHash<int, QByteArray> names;

    names[UuidRole] = "uuid";
    names[NameRole] = "name";
    names[OnlineRole] = "online";
    names[PairedRole] = "paired";
    names[BusyRole] = "busy";
    names[WakeableRole] = "wakeable";
    names[StatusUnknownRole] = "statusUnknown";
    names[ServerSupportedRole] = "serverSupported";
    names[DetailsRole] = "details";

    names[HostIdRole] = "hostId";
    names[StreamResolutionRole] = "streamResolution";
    return names;
}

int ComputerModel::indexForUuid(QString uuid) const
{
    if (uuid.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < m_Computers.count(); ++i) {
        QReadLocker lock(&m_Computers[i]->lock);
        if (m_Computers[i]->uuid == uuid) {
            return i;
        }
    }
    return -1;
}

QVariantList ComputerModel::resolutionPresets() const
{
    // Keep presets in ascending pixel count.
    return {QSize(1280, 720), QSize(1368, 1400), QSize(1920, 1080), QSize(1512, 1550),
            QSize(2560, 1440), QSize(2560, 1600), QSize(1920, 2560), QSize(2560, 1920), QSize(3840, 2160)};
}

bool ComputerModel::setStreamResolution(const QString& hostId, int width, int height)
{
    for (int row = 0; row < m_Computers.count(); row++) {
        if (m_Computers[row]->uuid == hostId) {
            const QSize size = width == 0 && height == 0 ? QSize() : QSize(width, height);
            if (!HostResolution::save(hostId, size)) {
                return false;
            }
            emit dataChanged(index(row), index(row), {StreamResolutionRole});
            return true;
        }
    }
    return false;
}

Session* ComputerModel::createDesktopSession(int computerIndex)
{
    if (computerIndex < 0 || computerIndex >= m_Computers.count()) {
        return nullptr;
    }

    NvComputer* computer = m_Computers[computerIndex];
    NvApp desktop;
    int runningAppId;
    bool appListEmpty;
    {
        QReadLocker lock(&computer->lock);
        if (computer->state != NvComputer::CS_ONLINE || computer->pairState != NvComputer::PS_PAIRED ||
                !computer->isSupportedServerVersion) {
            return nullptr;
        }
        runningAppId = computer->currentGameId;
        appListEmpty = computer->appList.isEmpty();
        for (const NvApp& app : std::as_const(computer->appList)) {
            const auto name = app.name.trimmed();
            const bool standardName = name.compare(QStringLiteral("Desktop"), Qt::CaseInsensitive) == 0;
            if (app.id <= 0 || (!standardName && name != QStringLiteral("\u30c7\u30b9\u30af\u30c8\u30c3\u30d7"))) {
                continue;
            }
            if (app.id == runningAppId) {
                desktop = app;
                break;
            }
            if (desktop.id <= 0 || standardName) {
                desktop = app;
            }
        }
    }

    if (desktop.id <= 0) {
        emit desktopLaunchFailed(appListEmpty
                                 ? tr("The app list is unavailable. Wait for this PC to refresh, then try again.")
                                 : tr("Add the Desktop app in Sunshine on this PC."));
        return nullptr;
    }
    if (runningAppId != 0 && runningAppId != desktop.id) {
        emit desktopLaunchFailed(tr("Another app is running. Open this PC's app list and quit it before launching Desktop."));
        return nullptr;
    }
    return new Session(computer, desktop, nullptr, true);
}

Session* ComputerModel::createSessionForCurrentGame(int computerIndex)
{
    if (computerIndex < 0 || computerIndex >= m_Computers.count()) {
        return nullptr;
    }

    NvComputer* computer = m_Computers[computerIndex];

    // We must currently be streaming a game to use this function
    Q_ASSERT(computer->currentGameId != 0);

    for (NvApp& app : computer->appList) {
        if (app.id == computer->currentGameId) {
            return new Session(computer, app);
        }
    }

    // We have a current running app but it's not in our app list
    Q_ASSERT(false);
    return nullptr;
}

void ComputerModel::deleteComputer(int computerIndex)
{
    if (computerIndex < 0 || computerIndex >= m_Computers.count()) {
        return;
    }

    beginRemoveRows(QModelIndex(), computerIndex, computerIndex);

    // m_Computer[computerIndex] will be deleted by this call
    m_ComputerManager->deleteHost(m_Computers[computerIndex]);

    // Remove the now invalid item
    m_Computers.removeAt(computerIndex);

    endRemoveRows();
}

class DeferredWakeHostTask : public QRunnable
{
public:
    DeferredWakeHostTask(NvComputer* computer)
        : m_Computer(computer) {}

    void run()
    {
        m_Computer->wake();
    }

private:
    NvComputer* m_Computer;
};

void ComputerModel::wakeComputer(int computerIndex)
{
    if (computerIndex < 0 || computerIndex >= m_Computers.count()) {
        return;
    }

    DeferredWakeHostTask* wakeTask = new DeferredWakeHostTask(m_Computers[computerIndex]);
    QThreadPool::globalInstance()->start(wakeTask);
}

void ComputerModel::renameComputer(int computerIndex, QString name)
{
    if (computerIndex < 0 || computerIndex >= m_Computers.count()) {
        return;
    }

    m_ComputerManager->renameHost(m_Computers[computerIndex], name);
}

QString ComputerModel::generatePinString()
{
    return m_ComputerManager->generatePinString();
}

class DeferredTestConnectionTask : public QObject, public QRunnable
{
    Q_OBJECT
public:
    void run()
    {
        unsigned int portTestResult = LiTestClientConnectivity("qt.conntest.moonlight-stream.org", 443, ML_PORT_FLAG_ALL);
        if (portTestResult == ML_TEST_RESULT_INCONCLUSIVE) {
            emit connectionTestCompleted(-1, QString());
        }
        else {
            char blockedPorts[512];
            LiStringifyPortFlags(portTestResult, "\n", blockedPorts, sizeof(blockedPorts));
            emit connectionTestCompleted(portTestResult, QString(blockedPorts));
        }
    }

signals:
    void connectionTestCompleted(int result, QString blockedPorts);
};

void ComputerModel::testConnectionForComputer(int)
{
    DeferredTestConnectionTask* testConnectionTask = new DeferredTestConnectionTask();
    QObject::connect(testConnectionTask, &DeferredTestConnectionTask::connectionTestCompleted,
                     this, &ComputerModel::connectionTestCompleted);
    QThreadPool::globalInstance()->start(testConnectionTask);
}

void ComputerModel::pairComputer(int computerIndex, QString pin)
{
    if (computerIndex < 0 || computerIndex >= m_Computers.count()) {
        return;
    }

    m_ComputerManager->pairHost(m_Computers[computerIndex], pin);
}

void ComputerModel::handlePairingCompleted(NvComputer*, QString error)
{
    emit pairingCompleted(error.isEmpty() ? QVariant() : error);
}

void ComputerModel::handleComputerStateChanged(NvComputer* computer)
{
    QVector<NvComputer*> newComputerList = m_ComputerManager->getComputers();

    // Reset the model if the structural layout of the list has changed
    if (m_Computers != newComputerList) {
        beginResetModel();
        m_Computers = newComputerList;
        endResetModel();
    }
    else {
        // Let the view know that this specific computer changed
        int index = m_Computers.indexOf(computer);
        emit dataChanged(createIndex(index, 0), createIndex(index, 0));
    }
}

#include "computermodel.moc"
