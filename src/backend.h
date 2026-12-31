#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <memory>

#include "desktop.h"
#include "duplicates.h"
#include "filetree.h"
#include "knowledge.h"
#include "nodemodel.h"
#include "scanner.h"

// The scan on screen and everything that can be asked of it. Nothing is
// scanned until the user picks something, and nothing leaves the computer.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged) // start, scanning or ready
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    // Whether the message is about something that was just trashed.
    Q_PROPERTY(bool offersUndo READ offersUndo NOTIFY messageChanged)
    Q_PROPERTY(QVariantList drives READ drives NOTIFY drivesChanged)
    Q_PROPERTY(QString homePath READ homePath CONSTANT)

    Q_PROPERTY(double scannedFiles READ scannedFiles NOTIFY progressed)
    Q_PROPERTY(double scannedBytes READ scannedBytes NOTIFY progressed)
    Q_PROPERTY(double scanProgress READ scanProgress NOTIFY progressed) // Below 0 when there is no telling.
    Q_PROPERTY(QString scanPath READ scanPath NOTIFY progressed)

    Q_PROPERTY(QString rootPath READ rootPath NOTIFY treeChanged)
    Q_PROPERTY(QVariantMap summary READ summary NOTIFY treeChanged)
    Q_PROPERTY(bool measuresLength READ measuresLength WRITE setMeasuresLength NOTIFY treeChanged)
    Q_PROPERTY(int currentId READ currentId NOTIFY currentChanged)
    Q_PROPERTY(QVariantList crumbs READ crumbs NOTIFY currentChanged)
    Q_PROPERTY(NodeModel *contents READ contents CONSTANT)
    Q_PROPERTY(QString sortBy READ sortBy WRITE setSortBy NOTIFY currentChanged)
    Q_PROPERTY(int selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)

    Q_PROPERTY(NodeModel *results READ results CONSTANT)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY filterChanged)
    Q_PROPERTY(int category READ category WRITE setCategory NOTIFY filterChanged) // -1 for any
    Q_PROPERTY(int age READ age WRITE setAge NOTIFY filterChanged) // Bucket in ages, -1 for any
    Q_PROPERTY(double resultBytes READ resultBytes NOTIFY resultsChanged)
    Q_PROPERTY(int resultCount READ resultCount NOTIFY resultsChanged)

    Q_PROPERTY(QVariantList categories READ categories NOTIFY treeChanged)
    Q_PROPERTY(QVariantList ages READ ages NOTIFY treeChanged)
    Q_PROPERTY(QVariantList hotSpots READ hotSpots NOTIFY treeChanged)
    Q_PROPERTY(QVariantList findings READ findings NOTIFY treeChanged)

    Q_PROPERTY(QString duplicateState READ duplicateState NOTIFY duplicatesChanged) // idle, looking or done
    Q_PROPERTY(double duplicateProgress READ duplicateProgress NOTIFY duplicatesChanged)
    Q_PROPERTY(QVariantList duplicates READ duplicates NOTIFY duplicatesChanged)
    Q_PROPERTY(double duplicateBytes READ duplicateBytes NOTIFY duplicatesChanged)

public:
    explicit Backend(Desktop *desktop, QObject *parent = nullptr);

    QString state() const { return m_state; }
    QString message() const { return m_message; }
    bool offersUndo() const { return m_offersUndo; }
    QVariantList drives() const;
    QString homePath() const { return QString::fromUtf8(m_desktop->home()); }

    double scannedFiles() const { return double(m_scanner.files()); }
    double scannedBytes() const { return double(m_scanner.bytes()); }
    double scanProgress() const;
    QString scanPath() const { return m_scanner.currentPath(); }

    std::shared_ptr<FileTree> tree() const { return m_tree; }
    QString rootPath() const { return m_tree ? m_tree->displayPath(FileTree::Root) : QString(); }
    QVariantMap summary() const { return m_summary; }
    bool measuresLength() const { return m_measuresLength; }
    void setMeasuresLength(bool on);
    int currentId() const { return m_tree ? int(m_current) : -1; }
    QVariantList crumbs() const;
    NodeModel *contents() { return &m_contents; }
    QString sortBy() const { return m_sortBy; }
    void setSortBy(const QString &key);
    int selectedId() const { return m_selected; }
    QVariantMap selected() const { return m_details; }

    NodeModel *results() { return &m_results; }
    QString query() const { return m_query; }
    void setQuery(const QString &query);
    int category() const { return m_category; }
    void setCategory(int category);
    int age() const { return m_age; }
    void setAge(int age);
    double resultBytes() const { return m_resultBytes; }
    int resultCount() const { return m_resultCount; }

    QVariantList categories() const { return m_categories; }
    QVariantList ages() const { return m_ages; }
    QVariantList hotSpots() const { return m_hotSpots; }
    QVariantList findings() const { return m_findings; }

    QString duplicateState() const { return m_duplicateState; }
    double duplicateProgress() const { return m_duplicateFinder.progress(); }
    QVariantList duplicates() const;
    double duplicateBytes() const;

    Q_INVOKABLE void scan(const QString &path);
    Q_INVOKABLE void pickFolder();
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void close();
    // Back to the last scan's results from the start page.
    Q_INVOKABLE void reopen();
    Q_INVOKABLE void refreshDrives();

    Q_INVOKABLE void enter(int id);
    Q_INVOKABLE void up();
    Q_INVOKABLE void select(int id);
    // Goes to the folder that holds it, with it selected.
    Q_INVOKABLE void locate(int id);
    Q_INVOKABLE void clearFilters();

    Q_INVOKABLE void reveal(int id);
    Q_INVOKABLE void openFile(int id);
    Q_INVOKABLE void openTerminal(int id);
    Q_INVOKABLE void copyPath(int id);
    Q_INVOKABLE void copyText(const QString &text);
    // Why it can't go to the trash, or nothing when it can.
    Q_INVOKABLE QString trashProblem(int id) const;
    Q_INVOKABLE void trash(int id);
    Q_INVOKABLE void undoTrash();
    Q_INVOKABLE void dismissMessage() { say({}); }

    Q_INVOKABLE void findDuplicates();
    Q_INVOKABLE void stopDuplicates();

    Q_INVOKABLE QVariantMap brief(int id) const;
    Q_INVOKABLE QString bytes(double bytes) const;
    Q_INVOKABLE QString ago(double seconds) const;
    Q_INVOKABLE QString percent(double share) const;
    Q_INVOKABLE QColor categoryColor(int category, bool light) const;

public slots:
    // Rebuilds the texts made here, after the language changed.
    void retranslate();

signals:
    void stateChanged();
    void messageChanged();
    void drivesChanged();
    void progressed();
    void treeChanged();
    void currentChanged();
    void selectionChanged();
    void filterChanged();
    void resultsChanged();
    void duplicatesChanged();

private:
    struct Trashed {
        quint32 id;
        QString inTrash;
        QByteArray original;
    };

    bool has(int id) const { return m_tree && m_tree->contains(id) && !gone(quint32(id)); }
    bool gone(quint32 id) const;
    void setState(const QString &state);
    void say(const QString &message, bool offerUndo = false);
    void show(std::shared_ptr<FileTree> tree);
    // Whatever depends on sizes, after a scan or something was trashed.
    void recount();
    void refreshContents();
    void refreshResults();
    void refreshDetails();
    int ageOf(const Node &node) const;

    Desktop *m_desktop;
    Scanner m_scanner;
    Duplicates m_duplicateFinder;
    QTimer m_tick, m_searchDelay;
    QElapsedTimer m_scanTime;
    QList<Drive> m_drives;

    std::shared_ptr<FileTree> m_tree;
    std::unique_ptr<Knowledge> m_knowledge;
    QString m_state = "start", m_message;
    QByteArray m_scanTarget;
    quint64 m_expected = 0; // What the drive says is used, when a whole drive is scanned.
    qint64 m_now = 0;
    double m_seconds = 0;
    bool m_measuresLength = false;
    quint32 m_current = 0;
    int m_selected = -1;
    QString m_sortBy = "size";
    NodeModel m_contents, m_results;
    QVariantMap m_summary, m_details;
    QVariantList m_categories, m_ages, m_hotSpots, m_findings;

    QString m_query;
    int m_category = -1, m_age = -1;
    double m_resultBytes = 0;
    int m_resultCount = 0;

    QList<Trashed> m_trashed;
    bool m_offersUndo = false;
    QString m_duplicateState = "idle";
    std::vector<Duplicates::Group> m_duplicates;
};
