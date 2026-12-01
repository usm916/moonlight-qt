#include "hostfoldermodel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUuid>
#include <algorithm>
#include <utility>

namespace {
const QString SettingsKey = QStringLiteral("hostFolders/v1");
}

HostFolderModel::HostFolderModel(QObject* parent)
    : HostFolderModel(new QSettings(), parent)
{
    m_Settings->setParent(this);
}

HostFolderModel::HostFolderModel(QSettings* settings, QObject* parent)
    : QAbstractListModel(parent)
    , m_Settings(settings)
{
    load();
    refresh();
}

int HostFolderModel::folderIndex(const QString& id) const
{
    for (int i = 0; i < m_Folders.size(); ++i) {
        if (m_Folders[i].id == id) {
            return i;
        }
    }
    return -1;
}

void HostFolderModel::load()
{
    const auto root = QJsonDocument::fromJson(m_Settings->value(SettingsKey).toByteArray()).object();
    for (const auto& value : root.value("folders").toArray()) {
        const auto obj = value.toObject();
        Folder folder { obj.value("id").toString(), obj.value("parent").toString(),
            obj.value("name").toString().trimmed() };
        if (!folder.id.isEmpty() && folderIndex(folder.id) < 0 && !folder.name.isEmpty() && folder.name != "."
            && folder.name != ".." && !folder.name.contains('/') && !folder.name.contains('\\')) {
            m_Folders.append(folder);
        }
    }
    // Repair missing parents and cycles without dropping the user's hosts.
    for (auto& folder : m_Folders) {
        QSet<QString> visited { folder.id };
        QString ancestor = folder.parent;
        while (!ancestor.isEmpty()) {
            int i = folderIndex(ancestor);
            if (i < 0 || visited.contains(ancestor)) {
                folder.parent.clear();
                break;
            }
            visited.insert(ancestor);
            ancestor = m_Folders[i].parent;
        }
    }
    const auto hosts = root.value("hosts").toObject();
    for (auto it = hosts.begin(); it != hosts.end(); ++it) {
        const auto folder = it.value().toString();
        if (!it.key().isEmpty() && folderIndex(folder) >= 0) {
            m_Membership.insert(it.key(), folder);
        }
    }
    const auto current = root.value("currentFolder").toString();
    if (folderIndex(current) >= 0) {
        m_Current = current;
    }
}

void HostFolderModel::save()
{
    QJsonArray folders;
    for (const auto& folder : std::as_const(m_Folders)) {
        folders.append(QJsonObject { { "id", folder.id }, { "parent", folder.parent }, { "name", folder.name } });
    }
    QJsonObject hosts;
    for (auto it = m_Membership.cbegin(); it != m_Membership.cend(); ++it) {
        hosts.insert(it.key(), it.value());
    }
    m_Settings->setValue(SettingsKey,
        QJsonDocument(QJsonObject { { "folders", folders }, { "hosts", hosts }, { "currentFolder", m_Current } })
            .toJson(QJsonDocument::Compact));
    m_Settings->sync();
    if (m_Settings->status() != QSettings::NoError) {
        emit saveFailed();
    }
}

QAbstractItemModel* HostFolderModel::sourceModel() const
{
    return m_Source;
}

void HostFolderModel::setSourceModel(QAbstractItemModel* source)
{
    if (m_Source == source) {
        return;
    }
    if (m_Source) {
        disconnect(m_Source, nullptr, this, nullptr);
    }
    m_Source = source;
    if (source) {
        connect(source, &QAbstractItemModel::modelReset, this, &HostFolderModel::refresh);
        connect(source, &QAbstractItemModel::rowsInserted, this, &HostFolderModel::refresh);
        connect(source, &QAbstractItemModel::rowsRemoved, this, &HostFolderModel::refresh);
        connect(source, &QAbstractItemModel::rowsMoved, this, &HostFolderModel::refresh);
        connect(source, &QAbstractItemModel::layoutChanged, this, &HostFolderModel::refresh);
        connect(source, &QAbstractItemModel::dataChanged, this, &HostFolderModel::refresh);
        connect(source, &QObject::destroyed, this, &HostFolderModel::refresh);
    }
    refresh();
    emit sourceModelChanged();
}

int HostFolderModel::sourceRole(const QByteArray& name) const
{
    return m_Source ? m_Source->roleNames().key(name, -1) : -1;
}

int HostFolderModel::hostRow(const QString& uuid) const
{
    if (!m_Source || uuid.isEmpty()) {
        return -1;
    }
    const int role = sourceRole("uuid");
    if (role < 0) {
        return -1;
    }
    for (int i = 0; i < m_Source->rowCount(); ++i) {
        if (m_Source->data(m_Source->index(i, 0), role).toString() == uuid) {
            return i;
        }
    }
    return -1;
}

void HostFolderModel::refresh()
{
    QVector<Entry> entries;
    QVector<Folder> children;
    for (const auto& folder : std::as_const(m_Folders)) {
        if (folder.parent == m_Current) {
            children.append(folder);
        }
    }
    std::sort(children.begin(), children.end(), [](const Folder& a, const Folder& b) {
        const int result = QString::compare(a.name, b.name, Qt::CaseInsensitive);
        return result == 0 ? a.id < b.id : result < 0;
    });
    for (const auto& folder : children) {
        entries.append({ folder.id, QString() });
    }
    if (m_Source) {
        const int role = sourceRole("uuid");
        for (int i = 0; role >= 0 && i < m_Source->rowCount(); ++i) {
            const auto uuid = m_Source->data(m_Source->index(i, 0), role).toString();
            if (!uuid.isEmpty() && m_Membership.value(uuid) == m_Current) {
                entries.append({ QString(), uuid });
            }
        }
    }
    if (entries != m_Entries) {
        beginResetModel();
        m_Entries = entries;
        endResetModel();
    }
    else if (!entries.isEmpty()) {
        emit dataChanged(index(0, 0), index(entries.size() - 1, 0));
    }
}

int HostFolderModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_Entries.size();
}

QHash<int, QByteArray> HostFolderModel::roleNames() const
{
    return { { Name, "name" }, { Online, "online" }, { Paired, "paired" }, { Busy, "busy" }, { Wakeable, "wakeable" },
        { StatusUnknown, "statusUnknown" }, { ServerSupported, "serverSupported" }, { Details, "details" },
        { Uuid, "uuid" }, { IsFolder, "isFolder" }, { FolderId, "folderId" },
        { HostId, "hostId" }, { StreamResolution, "streamResolution" } };
}

QVariant HostFolderModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.model() != this || index.row() < 0 || index.row() >= m_Entries.size()) {
        return {};
    }
    const auto& entry = m_Entries[index.row()];
    const bool folder = !entry.folder.isEmpty();
    if (role == IsFolder) {
        return folder;
    }
    if (role == FolderId) {
        return entry.folder;
    }
    if (role == Uuid || role == HostId) {
        return entry.uuid;
    }
    if (folder) {
        const int i = folderIndex(entry.folder);
        if (role == Name && i >= 0) {
            return m_Folders[i].name;
        }
        if (role == Online || role == Paired || role == Busy || role == Wakeable || role == StatusUnknown
            || role == ServerSupported) {
            return false;
        }
        return {};
    }
    const int row = hostRow(entry.uuid);
    const auto names = roleNames();
    const int mappedRole = names.contains(role) ? sourceRole(names.value(role)) : -1;
    return row >= 0 && mappedRole >= 0 ? m_Source->data(m_Source->index(row, 0), mappedRole) : QVariant();
}

QString HostFolderModel::currentFolder() const
{
    return m_Current;
}
QString HostFolderModel::currentPath() const
{
    return path(m_Current);
}

QString HostFolderModel::path(const QString& id) const
{
    QStringList parts;
    for (int i = folderIndex(id); i >= 0; i = folderIndex(m_Folders[i].parent)) {
        parts.prepend(m_Folders[i].name);
    }
    return parts.join(" / ");
}

QVariantList HostFolderModel::destinations() const
{
    QVariantList result { QVariantMap { { "folderId", QString() }, { "label", tr("Computers") } } };
    QVector<Folder> folders = m_Folders;
    std::sort(folders.begin(), folders.end(), [this](const Folder& a, const Folder& b) {
        return QString::compare(path(a.id), path(b.id), Qt::CaseInsensitive) < 0;
    });
    for (const auto& folder : folders) {
        result.append(QVariantMap { { "folderId", folder.id }, { "label", path(folder.id) } });
    }
    return result;
}

bool HostFolderModel::validName(QString name, QString parent, QString id) const
{
    name = name.trimmed();
    if (name.isEmpty() || name == "." || name == ".." || name.contains('/') || name.contains('\\')
        || (!parent.isEmpty() && folderIndex(parent) < 0)) {
        return false;
    }
    for (const auto& folder : m_Folders) {
        if (folder.id != id && folder.parent == parent && folder.name.compare(name, Qt::CaseInsensitive) == 0) {
            return false;
        }
    }
    return true;
}

QString HostFolderModel::createFolder(QString name)
{
    if (!validName(name, m_Current)) {
        return {};
    }
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_Folders.append({ id, m_Current, name.trimmed() });
    save();
    refresh();
    emit foldersChanged();
    return id;
}

bool HostFolderModel::renameFolder(QString id, QString name)
{
    const int i = folderIndex(id);
    if (i < 0 || !validName(name, m_Folders[i].parent, id)) {
        return false;
    }
    m_Folders[i].name = name.trimmed();
    save();
    refresh();
    emit foldersChanged();
    emit locationChanged();
    return true;
}

bool HostFolderModel::deleteFolder(QString id)
{
    const int i = folderIndex(id);
    if (i < 0) {
        return false;
    }
    const auto parent = m_Folders[i].parent;
    m_Folders.removeAt(i);
    // Preserve all lifted children, assigning a unique sibling name if needed.
    for (auto& folder : m_Folders) {
        if (folder.parent != id) {
            continue;
        }
        folder.parent = parent;
        const QString base = folder.name;
        int suffix = 2;
        while (!validName(folder.name, parent, folder.id)) {
            folder.name = base + QStringLiteral(" (%1)").arg(suffix++);
        }
    }
    for (auto it = m_Membership.begin(); it != m_Membership.end();) {
        if (it.value() == id) {
            if (parent.isEmpty()) {
                it = m_Membership.erase(it);
                continue;
            }
            it.value() = parent;
        }
        ++it;
    }
    if (m_Current == id) {
        m_Current = parent;
    }
    save();
    refresh();
    emit foldersChanged();
    emit locationChanged();
    return true;
}

bool HostFolderModel::moveComputer(QString uuid, QString folder)
{
    if (hostRow(uuid) < 0 || (!folder.isEmpty() && folderIndex(folder) < 0)) {
        return false;
    }
    if (folder.isEmpty()) {
        m_Membership.remove(uuid);
    }
    else {
        m_Membership.insert(uuid, folder);
    }
    save();
    refresh();
    return true;
}

bool HostFolderModel::openFolder(QString id)
{
    if (!id.isEmpty() && folderIndex(id) < 0) {
        return false;
    }
    if (m_Current != id) {
        m_Current = id;
        save();
        refresh();
        emit locationChanged();
    }
    return true;
}

bool HostFolderModel::goBack()
{
    const int i = folderIndex(m_Current);
    return i >= 0 && openFolder(m_Folders[i].parent);
}
