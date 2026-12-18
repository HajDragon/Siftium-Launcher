#include "UpdaterBridge.h"

#include "BuildConfig.h"
#include "updater/SelfUpdater.h"

UpdaterBridge::UpdaterBridge(SelfUpdater* updater, QObject* parent) : QObject(parent), m_up(updater)
{
    connect(m_up, &SelfUpdater::stateChanged, this, &UpdaterBridge::changed);
}

bool UpdaterBridge::available() const { return m_up->state() == SelfUpdater::Available; }
bool UpdaterBridge::busy() const { return m_up->state() == SelfUpdater::Checking || m_up->state() == SelfUpdater::Downloading; }
QString UpdaterBridge::latest() const { return m_up->latestVersion(); }
bool UpdaterBridge::inPlace() const { return m_up->canInstallInPlace(); }

QString UpdaterBridge::status() const
{
    QString text = tr("Version %1").arg(BuildConfig.versionString());
    switch (m_up->state()) {
        case SelfUpdater::Checking: return text + " · " + tr("checking for updates...");
        case SelfUpdater::UpToDate: return text + " · " + tr("you are up to date");
        case SelfUpdater::Available:
            text += " · " + tr("version %1 is available").arg(m_up->latestVersion());
            return m_up->error().isEmpty() ? text : text + " · " + m_up->error();
        case SelfUpdater::Downloading: return text + " · " + tr("downloading update...");
        case SelfUpdater::Failed: return text + " · " + tr("could not check: %1").arg(m_up->error());
        default: return text;
    }
}

void UpdaterBridge::check() { m_up->check(); }
void UpdaterBridge::install() { m_up->install(); }
