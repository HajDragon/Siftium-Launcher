#pragma once

#include <QObject>
#include <QString>

class SelfUpdater;

/** Update state for the glass UI (banner in MainView.qml), exposed as `updater`. */
class UpdaterBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString latest READ latest NOTIFY changed)
    Q_PROPERTY(bool inPlace READ inPlace NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)

public:
    explicit UpdaterBridge(SelfUpdater* updater, QObject* parent);

    bool available() const;
    bool busy() const;
    QString latest() const;
    bool inPlace() const;
    /** One line for the settings card: current version and update state. */
    QString status() const;

    Q_INVOKABLE void check();
    Q_INVOKABLE void install();

signals:
    void changed();

private:
    SelfUpdater* m_up;
};
