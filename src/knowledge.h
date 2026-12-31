#pragma once

#include <QCoreApplication>
#include <QList>
#include <QString>

#include "filetree.h"

// Knows the usual suspects: what a folder or file is, why it grows, and
// whether it can go. Judged from names and what sits beside them.
class Knowledge {
    Q_DECLARE_TR_FUNCTIONS(Knowledge)

public:
    enum Kind {
        None, NodeModules, BuildOutput, PythonEnv, GitHistory, Trash, AppCache, DevCache, Games, AiModels,
        PackageCache, Logs, CrashDumps, Containers, Flatpak, Snapshots, Downloads, VmDisks, DiskImages, OldBig,
        KindCount
    };
    enum Safety { Safe, Check, Keep };

    struct About {
        QString title;
        QString text;
        QString command; // Something to run in a terminal, when that is the right way.
        Safety safety = Check;
        bool judged = false; // Whether safety says anything.
        QString icon = "folder";
    };

    struct Finding {
        Kind kind = None;
        quint64 bytes = 0;
        std::vector<quint32> ids; // Largest first.
    };

    Knowledge(const FileTree &tree, const QByteArray &home, qint64 now) : m_tree(tree), m_home(home), m_now(now) {}

    Kind kindOf(quint32 id) const;
    static About about(Kind kind);
    About describe(quint32 id) const;

    // Everything recognized, each file counted once, largest first.
    std::vector<Finding> findings() const;
    // The few places that explain most of the total.
    std::vector<quint32> hotSpots(size_t most) const;

    // System and top-level folders the app won't move to the trash.
    static bool isProtected(const QByteArray &path, const QByteArray &home);

private:
    // The path below whichever home folder it is in, or nothing.
    QByteArray insideHome(const QByteArray &path) const;
    void collect(quint32 id, Kind inherited, std::vector<Finding> &found) const;

    const FileTree &m_tree;
    QByteArray m_home;
    qint64 m_now;
};
