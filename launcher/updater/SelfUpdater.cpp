#include "SelfUpdater.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QVersionNumber>

#include "BuildConfig.h"

static const char* LATEST_URL = "https://api.github.com/repos/HajDragon/Siftium-Launcher/releases/latest";

SelfUpdater::SelfUpdater(shared_qobject_ptr<QNetworkAccessManager> nam, QObject* parent) : QObject(parent), m_network(nam) {}

bool SelfUpdater::isNewer(const QString& candidate, const QString& current)
{
    auto parse = [](QString s) {
        if (s.startsWith('v'))
            s.remove(0, 1);
        return QVersionNumber::fromString(s);
    };
    auto a = parse(candidate), b = parse(current);
    return !a.isNull() && !b.isNull() && QVersionNumber::compare(a, b) > 0;
}

bool SelfUpdater::canInstallInPlace() const
{
#ifdef Q_OS_WIN
    if (m_assetUrl.isEmpty())
        return false;
    // Only copies placed by the setup program: portable and zip installs have no registry entry.
    QSettings reg("HKEY_CURRENT_USER\\Software\\Siftium", QSettings::NativeFormat);
    QString dir = reg.value("InstallDir").toString();
    return !dir.isEmpty() && QDir::cleanPath(dir).compare(QDir::cleanPath(QCoreApplication::applicationDirPath()), Qt::CaseInsensitive) == 0;
#else
    return false;
#endif
}

void SelfUpdater::setState(State s, const QString& error)
{
    m_state = s;
    m_error = error;
    emit stateChanged();
}

void SelfUpdater::check()
{
    if (m_state == Checking || m_state == Downloading)
        return;
    setState(Checking);
    QNetworkRequest req{ QUrl(LATEST_URL) };
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setHeader(QNetworkRequest::UserAgentHeader, "SiftiumLauncher");
    auto* reply = m_network->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setState(Failed, reply->errorString());
            return;
        }
        auto obj = QJsonDocument::fromJson(reply->readAll()).object();
        QString tag = obj["tag_name"].toString();
        if (tag.isEmpty()) {
            setState(Failed, tr("Unexpected reply from GitHub."));
            return;
        }
        m_latest = tag.startsWith('v') ? tag.mid(1) : tag;
        m_pageUrl = QUrl(obj["html_url"].toString());
        m_assetUrl.clear();
        m_assetName.clear();
        m_assetSha256.clear();
        const QString arch = QSysInfo::currentCpuArchitecture().contains("arm", Qt::CaseInsensitive) ? "aarch64" : "amd64";
        const QString prefix = QString("Siftium-Windows-Setup-%1-").arg(arch);
        for (const auto& a : obj["assets"].toArray()) {
            auto ao = a.toObject();
            QString name = ao["name"].toString();
            if (name.startsWith(prefix) && name.endsWith(".exe")) {
                m_assetUrl = QUrl(ao["browser_download_url"].toString());
                m_assetName = name;
                QString digest = ao["digest"].toString();  // "sha256:<hex>" when GitHub provides it
                if (digest.startsWith("sha256:"))
                    m_assetSha256 = digest.mid(7);
            }
        }
        setState(isNewer(m_latest, BuildConfig.versionString()) ? Available : UpToDate);
    });
}

void SelfUpdater::install()
{
    if (m_state != Available)
        return;
    if (!canInstallInPlace()) {
        QDesktopServices::openUrl(m_pageUrl);
        return;
    }
    setState(Downloading);
    QNetworkRequest req{ m_assetUrl };
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, "SiftiumLauncher");
    auto* reply = m_network->get(req);
    connect(reply, &QNetworkReply::downloadProgress, this, &SelfUpdater::progress);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        auto fail = [this](const QString& why) { setState(Available, why); };
        if (reply->error() != QNetworkReply::NoError)
            return fail(reply->errorString());
        QByteArray data = reply->readAll();
        if (!m_assetSha256.isEmpty() && QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() != m_assetSha256.toLatin1())
            return fail(tr("The downloaded update did not match its checksum."));
        QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(m_assetName);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
            return fail(tr("Could not save the update to %1.").arg(path));
        f.close();
        // The setup kills a running launcher, installs over the current folder, then we start the new one.
        QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        QString cmd = QString("\"%1\" /S && start \"\" \"%2\"").arg(QDir::toNativeSeparators(path), exe);
        if (!QProcess::startDetached("cmd.exe", { "/c", cmd }))
            return fail(tr("Could not start the installer."));
        QCoreApplication::quit();
    });
}
