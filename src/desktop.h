#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>

struct Drive {
    QString name;
    QByteArray path;
    QString device;
    QString fileSystem;
    quint64 total = 0;
    quint64 free = 0;
    quint64 used = 0;
};

// Everything the app asks of the desktop around it, so that tests can answer
// instead and never open a window or touch the real trash.
class Desktop : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    virtual QByteArray home() const;
    virtual QList<Drive> drives() const;
    // Opens the file manager: inside a folder, or with a file selected.
    virtual void reveal(const QByteArray &path, bool folder);
    virtual void open(const QByteArray &path);
    virtual void terminal(const QByteArray &folder);
    virtual void copy(const QString &text);
    // Asks for a folder through the desktop's own dialog, then emits folderPicked.
    virtual void pickFolder(const QString &title);
    // Moves to the trash. Returns where it went, or nothing and why.
    virtual QString trash(const QByteArray &path, QString *error);
    virtual bool untrash(const QString &inTrash, const QByteArray &original, QString *error);

signals:
    void folderPicked(const QByteArray &path);
    void failed(const QString &message);

private slots:
    void pickerAnswered(uint response, const QVariantMap &results);

private:
    QString m_request;
};
