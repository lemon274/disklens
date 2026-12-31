#pragma once

#include <QAbstractListModel>
#include <memory>

#include "filetree.h"

// A list of scanned files and folders, for a view to show.
class NodeModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)

public:
    enum Role { IdRole = Qt::UserRole, NameRole, FolderPathRole, BytesRole, ShareRole, RelativeRole, FilesRole, FolderRole, CategoryRole, ModifiedRole, NoteRole };

    explicit NodeModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}

    // Shares are of `whole` bytes; the bars are drawn against the largest row.
    void show(std::shared_ptr<FileTree> tree, std::vector<quint32> ids, quint64 whole);
    int count() const { return int(m_ids.size()); }
    const std::vector<quint32> &ids() const { return m_ids; }

    Q_INVOKABLE int idAt(int row) const { return row >= 0 && row < count() ? int(m_ids[size_t(row)]) : -1; }
    Q_INVOKABLE int rowOf(int id) const;

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void changed();

private:
    std::shared_ptr<FileTree> m_tree;
    std::vector<quint32> m_ids;
    quint64 m_whole = 0;
    quint64 m_largest = 0;
};
