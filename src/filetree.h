#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <vector>

#include "category.h"

// One scanned file or folder. A disk holds millions, so a node is a few dozen
// bytes: its name sits in the tree's shared text, and a folder's children are
// one contiguous run after it.
struct Node {
    enum Flag : quint8 {
        Folder = 1,
        Unreadable = 2,  // The folder can't be listed by this user.
        OtherDrive = 4,  // Something else is mounted here.
        Snapshots = 8,   // Shares its storage with the live files.
        CountedOnce = 16, // A second name, or a second mount, of something counted elsewhere.
        Special = 32,    // A link, socket or device: never opened.
        Removed = 64,    // Moved to the trash since the scan.
    };

    quint64 disk = 0;
    quint64 length = 0;
    quint32 parent = 0;
    quint32 first = 0;
    quint32 children = 0;
    quint32 files = 0;
    quint32 nameAt = 0;
    quint32 modified = 0; // For a folder, that of the newest file inside it.
    quint16 nameSize = 0;
    quint8 flags = 0;
    quint8 category = Category::Other; // For a folder, what fills most of it.

    bool folder() const { return flags & Folder; }
    bool removed() const { return flags & Removed; }
};

class FileTree {
public:
    static constexpr quint32 Root = 0;

    explicit FileTree(const QByteArray &rootPath);

    const Node &node(quint32 id) const { return m_nodes[id]; }
    quint32 size() const { return quint32(m_nodes.size()); }
    bool contains(qint64 id) const { return id >= 0 && id < qint64(m_nodes.size()); }

    // Which size everything is measured by: the space taken on the disk, or
    // the length of the files.
    void setMeasuresLength(bool on) { m_measuresLength = on; }
    quint64 bytes(quint32 id) const { return m_measuresLength ? m_nodes[id].length : m_nodes[id].disk; }

    QByteArrayView name(quint32 id) const;
    QByteArray path(quint32 id) const;
    QString displayName(quint32 id) const;
    QString displayPath(quint32 id) const { return QString::fromUtf8(path(id)); }
    // The path as people write it, with ~ for the home folder.
    QString shortPath(quint32 id) const;
    void setHome(const QByteArray &home) { m_home = home; }

    // The folder's present children, largest first.
    std::vector<quint32> children(quint32 id) const;
    // The child with this name, or 0: the root is nobody's child.
    quint32 child(quint32 id, QByteArrayView name) const;
    bool within(quint32 id, quint32 ancestor) const;

    // Building, done by the scanner.
    struct Entry {
        QByteArray name;
        Node node;
    };
    quint32 append(quint32 parent, const std::vector<Entry> &entries);
    void addFlags(quint32 id, quint8 flags) { m_nodes[id].flags |= flags; }
    void setModified(quint32 id, quint32 modified) { m_nodes[id].modified = modified; }
    void finish();

    // Takes a trashed node out of its folders' totals, and puts it back.
    void remove(quint32 id);
    void restore(quint32 id);

private:
    void adjust(quint32 id, bool add);

    std::vector<Node> m_nodes;
    std::string m_names;
    QByteArray m_rootPath, m_home;
    bool m_measuresLength = false;
};
