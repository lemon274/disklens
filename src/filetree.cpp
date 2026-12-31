#include "filetree.h"

#include <algorithm>
#include <array>

FileTree::FileTree(const QByteArray &rootPath) : m_rootPath(rootPath) {
    Node root;
    root.flags = Node::Folder;
    m_nodes.push_back(root);
}

QByteArrayView FileTree::name(quint32 id) const {
    if (id == Root)
        return m_rootPath == "/" ? QByteArrayView(m_rootPath) : QByteArrayView(m_rootPath).sliced(m_rootPath.lastIndexOf('/') + 1);
    const Node &n = m_nodes[id];
    return QByteArrayView(m_names.data() + n.nameAt, n.nameSize);
}

QString FileTree::displayName(quint32 id) const { return QString::fromUtf8(name(id)); }

QByteArray FileTree::path(quint32 id) const {
    std::vector<quint32> chain;
    for (; id != Root; id = m_nodes[id].parent)
        chain.push_back(id);
    QByteArray path = m_rootPath;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        if (!path.endsWith('/'))
            path += '/';
        path += name(*it);
    }
    return path;
}

QString FileTree::shortPath(quint32 id) const {
    const QByteArray full = path(id);
    const bool inside = !m_home.isEmpty() && (full == m_home || full.startsWith(m_home + '/'));
    return QString::fromUtf8(inside ? '~' + full.sliced(m_home.size()) : full);
}

std::vector<quint32> FileTree::children(quint32 id) const {
    const Node &n = m_nodes[id];
    std::vector<quint32> ids;
    ids.reserve(n.children);
    for (quint32 i = n.first; i < n.first + n.children; ++i)
        if (!m_nodes[i].removed())
            ids.push_back(i);
    std::sort(ids.begin(), ids.end(), [this](quint32 a, quint32 b) {
        return bytes(a) != bytes(b) ? bytes(a) > bytes(b) : name(a).compare(name(b)) < 0;
    });
    return ids;
}

quint32 FileTree::child(quint32 id, QByteArrayView wanted) const {
    const Node &n = m_nodes[id];
    for (quint32 i = n.first; i < n.first + n.children; ++i)
        if (!m_nodes[i].removed() && name(i) == wanted)
            return i;
    return Root;
}

bool FileTree::within(quint32 id, quint32 ancestor) const {
    while (id != ancestor && id != Root)
        id = m_nodes[id].parent;
    return id == ancestor;
}

quint32 FileTree::append(quint32 parent, const std::vector<Entry> &entries) {
    const quint32 first = quint32(m_nodes.size());
    for (const Entry &entry : entries) {
        Node n = entry.node;
        n.parent = parent;
        n.nameAt = quint32(m_names.size());
        n.nameSize = quint16(entry.name.size());
        m_names.append(entry.name.constData(), size_t(entry.name.size()));
        m_nodes.push_back(n);
    }
    m_nodes[parent].first = first;
    m_nodes[parent].children = quint32(entries.size());
    return first;
}

void FileTree::finish() {
    // Children always come after their folder, so one pass from the end adds
    // every folder up before its parent needs it.
    using Totals = std::array<quint64, Category::Count>;
    std::vector<quint32> slot(m_nodes.size(), 0);
    std::vector<Totals> totals;
    std::vector<quint32> newest(m_nodes.size(), 0);
    for (quint32 i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i].folder()) {
            slot[i] = quint32(totals.size());
            totals.push_back({});
        }
    }
    for (quint32 i = quint32(m_nodes.size()); i-- > 0;) {
        Node &n = m_nodes[i];
        if (n.folder()) {
            if (newest[i])
                n.modified = newest[i];
            const Totals &mine = totals[slot[i]];
            const auto top = std::max_element(mine.begin(), mine.end());
            n.category = *top ? quint8(top - mine.begin()) : quint8(Category::Other);
        }
        if (i == Root)
            break;
        Node &up = m_nodes[n.parent];
        up.disk += n.disk;
        up.length += n.length;
        up.files += n.folder() ? n.files : 1;
        // Any change to what a folder lists touches the folder, a file being
        // removed too, so only files say how old its contents are.
        if (!n.folder() || n.files)
            newest[n.parent] = std::max(newest[n.parent], n.modified);
        Totals &above = totals[slot[n.parent]];
        if (n.folder()) {
            const Totals &mine = totals[slot[i]];
            for (int c = 0; c < Category::Count; ++c)
                above[c] += mine[c];
        } else {
            above[n.category] += n.disk ? n.disk : n.length;
        }
    }
}

void FileTree::adjust(quint32 id, bool add) {
    const Node n = m_nodes[id];
    const quint32 files = n.folder() ? n.files : 1;
    for (quint32 up = id; up != Root;) {
        up = m_nodes[up].parent;
        Node &p = m_nodes[up];
        p.disk = add ? p.disk + n.disk : p.disk - n.disk;
        p.length = add ? p.length + n.length : p.length - n.length;
        p.files = add ? p.files + files : p.files - files;
    }
}

void FileTree::remove(quint32 id) {
    if (id == Root || m_nodes[id].removed())
        return;
    adjust(id, false);
    m_nodes[id].flags |= Node::Removed;
}

void FileTree::restore(quint32 id) {
    if (!m_nodes[id].removed())
        return;
    m_nodes[id].flags &= quint8(~Node::Removed);
    adjust(id, true);
}
