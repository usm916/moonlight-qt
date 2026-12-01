#include "backend/computermanager.h"
#include "streaming/session.h"

#include <QAbstractListModel>

class ComputerModel : public QAbstractListModel
{
    Q_OBJECT

    enum Roles
    {
        NameRole = Qt::UserRole,
        OnlineRole,
        PairedRole,
        BusyRole,
        WakeableRole,
        StatusUnknownRole,
        ServerSupportedRole,
        UuidRole,
        DetailsRole,
        HostIdRole,
        StreamResolutionRole
    };

public:
    explicit ComputerModel(QObject* object = nullptr);

    // Must be called before any QAbstractListModel functions
    Q_INVOKABLE void initialize(ComputerManager* computerManager);

    QVariant data(const QModelIndex &index, int role) const override;

    int rowCount(const QModelIndex &parent) const override;

    virtual QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief Resolve a host UUID immediately before an operation.
     *
     * @param uuid Stable host identity.
     * @return Current source row, or -1 if the host disappeared.
     */
    Q_INVOKABLE int indexForUuid(QString uuid) const;

    Q_INVOKABLE void deleteComputer(int computerIndex);

    Q_INVOKABLE QString generatePinString();

    Q_INVOKABLE void pairComputer(int computerIndex, QString pin);

    Q_INVOKABLE void testConnectionForComputer(int computerIndex);

    Q_INVOKABLE void wakeComputer(int computerIndex);

    Q_INVOKABLE void renameComputer(int computerIndex, QString name);

    Q_INVOKABLE Session* createSessionForCurrentGame(int computerIndex);

    /** @brief Return the incoming resolution presets in ascending pixel count. */
    Q_INVOKABLE QVariantList resolutionPresets() const;
    /** @brief Store or clear only the resolution override for the selected stable host ID. */
    Q_INVOKABLE bool setStreamResolution(const QString& hostId, int width, int height);
    /** @brief Create a Desktop session after checking the selected host and running application. */
    Q_INVOKABLE Session* createDesktopSession(int computerIndex);

signals:
    void pairingCompleted(QVariant error);
    void connectionTestCompleted(int result, QString blockedPorts);
    void desktopLaunchFailed(QString message);

private slots:
    void handleComputerStateChanged(NvComputer* computer);

    void handlePairingCompleted(NvComputer* computer, QString error);

private:
    QVector<NvComputer*> m_Computers;
    ComputerManager* m_ComputerManager;
};
