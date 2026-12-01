#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <QSettings>
#include <QVariantList>

/**
 * @brief Client-local folders and UUID-based host membership, independent of pairing settings.
 */
class HostFolderModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(QString currentFolder READ currentFolder NOTIFY locationChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY locationChanged)
    Q_PROPERTY(QVariantList destinations READ destinations NOTIFY foldersChanged)

public:
    /**
     * @brief Load client-local folder metadata using the application settings.
     *
     * @param parent Owning QObject, or null.
     */
    explicit HostFolderModel(QObject* parent = nullptr);
    /**
     * @brief Load folder metadata from caller-owned settings.
     *
     * @param settings Settings instance that outlives this model.
     * @param parent Owning QObject, or null.
     */
    HostFolderModel(QSettings* settings, QObject* parent);

    /**
     * @brief Return the flat host source, whose roles include name and uuid.
     *
     * @return Current source model, or null.
     */
    QAbstractItemModel* sourceModel() const;
    /**
     * @brief Observe structural and status changes from the flat host model.
     *
     * @param source Host model, or null to detach it.
     */
    void setSourceModel(QAbstractItemModel* source);
    /**
     * @brief Count visible folders and hosts.
     *
     * @param parent Only the invalid root index has rows.
     * @return Number of rows.
     */
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    /**
     * @brief Read folder metadata or the current source host data by UUID.
     *
     * @param index Visible row index.
     * @param role Requested model role.
     * @return Role value, or an invalid variant for an unsupported request.
     */
    QVariant data(const QModelIndex& index, int role) const override;
    /**
     * @brief Expose the host roles and folder identity to QML.
     *
     * @return Role names used by PcView.
     */
    QHash<int, QByteArray> roleNames() const override;
    /**
     * @brief Return the current folder identity.
     *
     * @return Folder ID, or empty for root.
     */
    QString currentFolder() const;
    /**
     * @brief Return the current folder breadcrumb.
     *
     * @return Folder names separated by slashes, or empty for root.
     */
    QString currentPath() const;
    /**
     * @brief List available PC move destinations, starting with root.
     *
     * @return Maps containing stable folderId and display label fields.
     */
    QVariantList destinations() const;

    /**
     * @brief Create a folder inside the current folder.
     *
     * @param name Unique sibling name; surrounding whitespace is removed.
     * @return New stable folder ID, or empty for invalid input.
     */
    Q_INVOKABLE QString createFolder(QString name);
    /**
     * @brief Rename a folder without changing its identity or host membership.
     *
     * @param id Existing folder ID.
     * @param name Unique sibling name.
     * @return True on success.
     */
    Q_INVOKABLE bool renameFolder(QString id, QString name);
    /**
     * @brief Lift direct children and hosts to the parent without deleting any hosts.
     *
     * @param id Folder to remove; child name collisions receive numeric suffixes.
     * @return True if the folder existed.
     */
    Q_INVOKABLE bool deleteFolder(QString id);
    /**
     * @brief Move an existing source host identified by UUID.
     *
     * @param uuid Host identity, independent of its row and name.
     * @param folder Destination ID, or empty for root.
     * @return True if the host and destination exist.
     */
    Q_INVOKABLE bool moveComputer(QString uuid, QString folder);
    /**
     * @brief Enter a folder or the root and persist the location for the next launch.
     *
     * @param id Folder ID, or empty for root.
     * @return True if the destination exists.
     */
    Q_INVOKABLE bool openFolder(QString id);
    /**
     * @brief Navigate to the current folder's parent.
     *
     * @return False at root, true after navigating to the parent.
     */
    Q_INVOKABLE bool goBack();
    /**
     * @brief Validate a proposed sibling name.
     *
     * @param name Candidate name.
     * @param parent Parent folder ID, or empty for root.
     * @param id Folder to exclude from duplicate checks when renaming.
     * @return True for a nonblank, unique name without path separators.
     */
    Q_INVOKABLE bool validName(QString name, QString parent, QString id = QString()) const;

signals:
    /** @brief The host source changed. */
    void sourceModelChanged();
    /** @brief The folder or its displayed breadcrumb changed. */
    void locationChanged();
    /** @brief The folder destination list changed. */
    void foldersChanged();
    /** @brief Folder metadata could not be persisted to disk. */
    void saveFailed();

private:
    /** @brief Persisted folder identity and parent relationship. */
    struct Folder
    {
        QString id; ///< Stable folder ID.
        QString parent; ///< Parent ID, or empty for root.
        QString name; ///< Display name.
    };
    /** @brief Visible row identified by either folder ID or host UUID. */
    struct Entry
    {
        QString folder; ///< Folder identity, or empty for a host.
        QString uuid; ///< Host identity, or empty for a folder.
        bool operator==(const Entry& other) const
        {
            return folder == other.folder && uuid == other.uuid;
        }
    };
    /** @brief QML roles independent of the source model's numeric role IDs. */
    enum Role
    {
        Name = Qt::UserRole,
        Online,
        Paired,
        Busy,
        Wakeable,
        StatusUnknown,
        ServerSupported,
        Details,
        Uuid,
        IsFolder,
        FolderId,
        HostId,
        StreamResolution
    };

    /**
     * @brief Load valid acyclic folders and restore the last location from our dedicated settings key.
     *
     * Missing or deleted saved folders fall back to root without modifying host settings.
     */
    void load();
    /**
     * @brief Persist folder metadata and the current location without modifying host or certificate keys.
     */
    void save();
    /** @brief Refresh visible entries, preserving delegates for status-only updates. */
    void refresh();
    /** @brief Find a folder ID, returning -1 when absent. */
    int folderIndex(const QString& id) const;
    /** @brief Resolve a host UUID in the current source, returning -1 when absent. */
    int hostRow(const QString& uuid) const;
    /** @brief Resolve a source role name, returning -1 when unsupported. */
    int sourceRole(const QByteArray& name) const;
    /** @brief Build the breadcrumb for an existing folder or root. */
    QString path(const QString& id) const;

    QSettings* m_Settings; ///< Application settings; only hostFolders/v1 is written.
    QPointer<QAbstractItemModel> m_Source; ///< Flat host source, cleared automatically on destruction.
    QVector<Folder> m_Folders; ///< Persisted folder definitions.
    QHash<QString, QString> m_Membership; ///< UUID to folder membership; absent means root.
    QVector<Entry> m_Entries; ///< Currently visible stable row identities.
    QString m_Current; ///< Last opened folder identity, restored on startup; empty means root.
};
