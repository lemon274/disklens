#include "nodemodel.h"

#include <algorithm>

void NodeModel::show(std::shared_ptr<FileTree> tree, std::vector<quint32> ids, quint64 whole) {
    beginResetModel();
    m_tree = std::move(tree);
    m_ids = std::move(ids);
    m_whole = whole;
    m_largest = 0;
    for (quint32 id : m_ids)
        m_largest = std::max(m_largest, m_tree->bytes(id));
    endResetModel();
    emit changed();
}

int NodeModel::rowOf(int id) const {
    const auto it = std::find(m_ids.begin(), m_ids.end(), quint32(id));
    return id < 0 || it == m_ids.end() ? -1 : int(it - m_ids.begin());
}

QVariant NodeModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= count())
        return {};
    const quint32 id = m_ids[size_t(index.row())];
    const Node &node = m_tree->node(id);
    switch (role) {
    case IdRole: return int(id);
    case NameRole: return m_tree->displayName(id);
    case FolderPathRole: return id == FileTree::Root ? QString() : m_tree->shortPath(node.parent);
    case BytesRole: return double(m_tree->bytes(id));
    case ShareRole: return m_whole ? double(m_tree->bytes(id)) / double(m_whole) : 0.0;
    case RelativeRole: return m_largest ? double(m_tree->bytes(id)) / double(m_largest) : 0.0;
    case FilesRole: return int(node.files);
    case FolderRole: return node.folder();
    case CategoryRole: return int(node.category);
    case ModifiedRole: return double(node.modified);
    case NoteRole:
        return node.flags & Node::OtherDrive ? "drive" : node.flags & Node::Snapshots ? "snapshots"
               : node.flags & Node::Unreadable ? "locked" : node.flags & Node::CountedOnce ? "counted" : "";
    default: return {};
    }
}

QHash<int, QByteArray> NodeModel::roleNames() const {
    return {{IdRole, "nodeId"}, {NameRole, "name"}, {FolderPathRole, "folderPath"}, {BytesRole, "bytes"},
            {ShareRole, "share"}, {RelativeRole, "relative"}, {FilesRole, "files"}, {FolderRole, "folder"},
            {CategoryRole, "category"}, {ModifiedRole, "modified"}, {NoteRole, "note"}};
}
