// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Siftium Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "ServerManager.h"

#include <algorithm>

#include <QDir>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "Application.h"
#include "FileSystem.h"
#include "MMCZip.h"
#include "Version.h"
#include "net/ChecksumValidator.h"
#include "net/Download.h"
#include "servers/PlayitManager.h"
#include "settings/SettingsObject.h"

static const QString METADATA_FILE = "siftium-server.json";
static const QString FABRIC_JAR = "fabric-server-launch.jar";
static const QString QUILT_JAR = "quilt-server-launch.jar";

QStringList launchArgs(const QString& dir, const QJsonObject& metadata)
{
    auto loader = metadata.value("loader").toString();
    auto jarArgs = [&](const QString& jar) -> QStringList
    { return QFile::exists(FS::PathCombine(dir, jar)) ? QStringList{"-jar", jar} : QStringList{}; };
    if (loader == "fabric")
        return jarArgs(FABRIC_JAR);
    if (loader == "quilt")
        return jarArgs(QUILT_JAR);
    if (loader != "forge" && loader != "neoforge")
        return jarArgs("server.jar");

    // Forge 1.17+ and NeoForge start from a Java argument file, like their
    // run scripts; older Forge from a runnable jar.
#ifdef Q_OS_WIN
    QString argsFile = "win_args.txt";
#else
    QString argsFile = "unix_args.txt";
#endif
    QDirIterator it(FS::PathCombine(dir, "libraries"), {argsFile}, QDir::Files,
                    QDirIterator::Subdirectories);
    if (it.hasNext())
        return {"@" + QDir(dir).relativeFilePath(it.next())};
    for (auto& jar : QDir(dir).entryList({"forge*.jar", "neoforge*.jar"}, QDir::Files))
        if (!jar.contains("installer"))
            return {"-jar", jar};
    return {};
}

QString parseLatestInstaller(const QByteArray& json)
{
    for (auto value : QJsonDocument::fromJson(json).array())
    {
        auto entry = value.toObject();
        // Quilt's list has no stable flag and is newest first.
        if (!entry.contains("stable") || entry.value("stable").toBool())
            return entry.value("version").toString();
    }
    return {};
}

// The mod's id and version from a mods.toml (Forge, NeoForge).
static QPair<QString, QString> tomlMod(const QByteArray& toml)
{
    static const QRegularExpression id(R"re(^\s*modId\s*=\s*"([^"]+)")re",
                                       QRegularExpression::MultilineOption);
    static const QRegularExpression version(R"re(^\s*version\s*=\s*"([^"]+)")re",
                                            QRegularExpression::MultilineOption);
    auto text = QString::fromUtf8(toml);
    return {id.match(text).captured(1), version.match(text).captured(1)};
}

QStringList serverModFiles(const QString& modsDir, const QString& loader)
{
    struct Pick
    {
        QString file;
        Version version;
    };
    bool forgeLike = loader == "forge" || loader == "neoforge";
    QHash<QString, Pick> newest;
    for (auto& info : QDir(modsDir).entryInfoList({"*.jar"}, QDir::Files, QDir::Name))
    {
        QuaZip zip(info.absoluteFilePath());
        if (!zip.open(QuaZip::mdUnzip))
            continue;
        QString id, version;
        bool clientOnly = false;
        if (forgeLike)
        {
            // Forge mods can't mark themselves client-only, so all are kept.
            auto toml = MMCZip::readFile(&zip, "META-INF/neoforge.mods.toml");
            if (!toml)
                toml = MMCZip::readFile(&zip, "META-INF/mods.toml");
            if (toml)
                std::tie(id, version) = tomlMod(*toml);
            else if (auto info = MMCZip::readFile(&zip, "mcmod.info"))
            {
                auto mod = QJsonDocument::fromJson(*info).array().first().toObject();
                id = mod.value("modid").toString();
                version = mod.value("version").toString();
            }
        }
        else
        {
            std::optional<QByteArray> quilt;
            if (loader == "quilt")
                quilt = MMCZip::readFile(&zip, "quilt.mod.json");
            if (quilt)
            {
                auto mod = QJsonDocument::fromJson(*quilt).object();
                id = mod["quilt_loader"].toObject().value("id").toString();
                version = mod["quilt_loader"].toObject().value("version").toString();
                clientOnly = mod["minecraft"].toObject().value("environment").toString() == "client";
            }
            else if (auto json = MMCZip::readFile(&zip, "fabric.mod.json"))
            {
                auto mod = QJsonDocument::fromJson(*json).object();
                id = mod.value("id").toString();
                version = mod.value("version").toString();
                clientOnly = mod.value("environment").toString() == "client";
            }
        }
        if (id.isEmpty() || clientOnly)
            continue;  // not a mod for this loader, or not for servers
        Version parsed(version);
        if (!newest.contains(id) || newest[id].version < parsed)
            newest[id] = {info.fileName(), parsed};
    }
    QStringList files;
    for (auto& pick : newest)
        files << pick.file;
    return files;
}

ServerManager::ServerManager(QObject* parent)
    : QObject(parent), m_playit(new PlayitManager(this))
{
}

ServerManager::~ServerManager()
{
    // Give running servers the chance to save their worlds before we exit.
    // Tell every server first so they all save at the same time.
    for (auto process : std::as_const(m_processes))
    {
        process->disconnect(this);
        process->write("stop\n");
    }
    for (auto process : std::as_const(m_processes))
    {
        if (!process->waitForFinished(30000))
        {
            process->kill();
            process->waitForFinished(5000);
        }
    }
}

bool ServerManager::isValidName(const QString& name)
{
    // The name becomes a folder name, so keep it to characters that are safe
    // on every OS and can't escape the servers folder.
    static const QRegularExpression valid(
        "^[A-Za-z0-9_-]([A-Za-z0-9 _.-]{0,38}[A-Za-z0-9_-])?$");
    return valid.match(name).hasMatch();
}

QString ServerManager::rootDir() const
{
    return QDir("servers").absolutePath();
}

QString ServerManager::serverDir(const QString& name) const
{
    return FS::PathCombine(rootDir(), name);
}

QStringList ServerManager::servers() const
{
    QStringList result;
    QDir root(rootDir());
    for (auto& name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot,
                                     QDir::Name | QDir::IgnoreCase))
    {
        if (QFile::exists(FS::PathCombine(root.filePath(name), "server.jar")))
            result << name;
    }
    return result;
}

bool ServerManager::isRunning(const QString& name) const
{
    return m_processes.contains(name);
}

QString ServerManager::log(const QString& name) const
{
    return m_logs.value(name);
}

void ServerManager::append(const QString& name, const QString& text)
{
    // Keep only the most recent output so long-running servers don't grow
    // memory without bound; the full log is in the server's logs/ folder.
    static const qsizetype MAX_LOG = 1024 * 1024;
    auto& log = m_logs[name];
    log += text;
    if (log.size() > MAX_LOG)
        log.remove(0, log.size() - MAX_LOG);

    // Count players from whole lines; output can arrive mid-line.
    auto& partial = m_partialLines[name];
    partial += text;
    auto lines = partial.split('\n');
    partial = lines.takeLast();
    int before = m_players.value(name);
    for (auto& line : lines)
    {
        m_players[name] = qMax(0, m_players.value(name) + playerDelta(line));
        if (!m_ready.contains(name) && isReadyLine(line))
        {
            m_ready.insert(name);
            emit serverReady(name);
        }
    }
    emit logAppended(name, text);
    if (m_players.value(name) != before)
        emit stateChanged(name);
}

QString ServerManager::start(const QString& name)
{
    if (isRunning(name))
        return {};
    auto dir = serverDir(name);
    auto args = launchArgs(dir, metadata(name));
    if (args.isEmpty())
        return tr("Server '%1' is missing its server files.").arg(name);

    auto java = javaForMajor(metadata(name).value("javaMajor").toInt(8));
    auto process = new QProcess(this);
    process->setWorkingDirectory(dir);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::readyRead, this,
            [this, name, process]
            { append(name, QString::fromLocal8Bit(process->readAll())); });
    connect(process, &QProcess::finished, this,
            [this, name, process](int code, QProcess::ExitStatus)
            {
                append(name, tr("\n[Siftium] Server stopped (exit code %1).\n")
                                 .arg(code));
                stopped(name, process);
            });
    connect(process, &QProcess::errorOccurred, this,
            [this, name, process](QProcess::ProcessError error)
            {
                if (error != QProcess::FailedToStart)
                    return;
                append(name, tr("\n[Siftium] Could not start Java: %1\n")
                                 .arg(process->errorString()));
                stopped(name, process);
            });

    m_processes.insert(name, process);
    m_started.insert(name, QDateTime::currentDateTimeUtc());
    append(name, tr("[Siftium] Starting %1 with %2\n").arg(name, java));
    auto limits = resources(name);
    auto usedGb = diskUsage(name) / double(1 << 30);
    if (usedGb > limits.storageGb)
        append(name, tr("[Siftium] Warning: the server uses %1 GB, more than its %2 GB storage.\n")
                         .arg(usedGb, 0, 'f', 1)
                         .arg(limits.storageGb));
    process->start(java, resourceArgs(limits) + args + QStringList{"nogui"});
    emit stateChanged(name);
    return {};
}

void ServerManager::stopped(const QString& name, QProcess* process)
{
    m_processes.remove(name);
    bool wasReady = m_ready.remove(name);
    m_players.remove(name);
    m_started.remove(name);
    m_partialLines.remove(name);
    process->deleteLater();
    m_addresses.remove(name);
    if (m_addresses.isEmpty())
        m_playit->stopAgent();
    emit stateChanged(name);
    if (wasReady)
        emit serverStopped(name);
}

QJsonObject ServerManager::metadata(const QString& name) const
{
    QFile file(FS::PathCombine(serverDir(name), METADATA_FILE));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool ServerManager::writeMetadata(const QString& name, const QJsonObject& data)
{
    try
    {
        FS::write(FS::PathCombine(serverDir(name), METADATA_FILE),
                  QJsonDocument(data).toJson());
        return true;
    }
    catch (const Exception& e)
    {
        qWarning() << "Could not save server metadata:" << e.cause();
        return false;
    }
}

QString ServerManager::version(const QString& name) const
{
    return metadata(name).value("version").toString();
}

int ServerManager::players(const QString& name) const
{
    return m_players.value(name);
}

QDateTime ServerManager::startedAt(const QString& name) const
{
    return m_started.value(name);
}

int ServerManager::playerDelta(const QString& logLine)
{
    // "[12:00:00] [Server thread/INFO]: Steve joined the game". Player names
    // are letters, digits and _, so chat like "<sam> joined the game" doesn't
    // match.
    static const QRegularExpression joined(
        R"(\]: [A-Za-z0-9_]{1,16} joined the game\s*$)");
    static const QRegularExpression left(
        R"(\]: [A-Za-z0-9_]{1,16} left the game\s*$)");
    if (joined.match(logLine).hasMatch())
        return 1;
    if (left.match(logLine).hasMatch())
        return -1;
    return 0;
}

bool ServerManager::isReadyLine(const QString& logLine)
{
    static const QRegularExpression ready(
        R"(\]: Done \([0-9.,]+s\)! For help)");
    return ready.match(logLine).hasMatch();
}

QString ServerManager::propertiesPath(const QString& name) const
{
    return FS::PathCombine(serverDir(name), "server.properties");
}

QString ServerManager::property(const QString& name, const QString& key,
                                const QString& fallback) const
{
    QFile file(propertiesPath(name));
    if (file.open(QIODevice::ReadOnly))
    {
        for (auto& [k, value] :
             parseProperties(QString::fromUtf8(file.readAll())))
        {
            if (k == key && !value.isEmpty())
                return value;
        }
    }
    return fallback;
}

int ServerManager::port(const QString& name) const
{
    int port = property(name, "server-port").toInt();
    return port > 0 ? port : 25565;
}

bool ServerManager::sharesOnline(const QString& name) const
{
    return metadata(name).value("playit").toBool();
}

void ServerManager::setSharesOnline(const QString& name, bool share)
{
    auto data = metadata(name);
    data.insert("playit", share);
    writeMetadata(name, data);
}

bool ServerManager::sharesOnTailscale(const QString& name) const
{
    return metadata(name).value("tailscale").toBool();
}

void ServerManager::setSharesOnTailscale(const QString& name, bool share)
{
    auto data = metadata(name);
    data.insert("tailscale", share);
    writeMetadata(name, data);
}

ServerResources ServerManager::resources(const QString& name) const
{
    return resourcesFromMetadata(metadata(name));
}

void ServerManager::setResources(const QString& name, const ServerResources& resources)
{
    auto r = normalizeResources(resources);
    auto data = metadata(name);
    data.insert("resources", QJsonObject{{"preset", r.preset},
                                         {"ramGb", r.ramGb},
                                         {"cpus", r.cpus},
                                         {"storageGb", r.storageGb}});
    writeMetadata(name, data);
}

qint64 ServerManager::diskUsage(const QString& name) const
{
    qint64 total = 0;
    QDirIterator it(serverDir(name), QDir::Files | QDir::Hidden | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext())
        total += it.nextFileInfo().size();
    return total;
}

QList<ServerResources> resourcePresets()
{
    return {{"lite", 2, 2, 10},
            {"standard", 4, 4, 25},
            {"high", 8, 6, 50},
            {"ultra", 16, 8, 100}};
}

ServerResources normalizeResources(ServerResources r)
{
    r.ramGb = std::clamp(r.ramGb, 1, 256);
    r.cpus = std::clamp(r.cpus, 1, 128);
    r.storageGb = std::clamp(r.storageGb, 1, 16384);
    r.preset = "custom";
    for (auto& p : resourcePresets())
        if (p.ramGb == r.ramGb && p.cpus == r.cpus && p.storageGb == r.storageGb)
            r.preset = p.preset;
    return r;
}

ServerResources resourcesFromMetadata(const QJsonObject& metadata)
{
    auto json = metadata.value("resources").toObject();
    if (json.isEmpty())
        return resourcePresets().first();
    ServerResources r;
    r.ramGb = json.value("ramGb").toInt(r.ramGb);
    r.cpus = json.value("cpus").toInt(r.cpus);
    r.storageGb = json.value("storageGb").toInt(r.storageGb);
    return normalizeResources(r);
}

QStringList resourceArgs(const ServerResources& resources)
{
    return {QString("-Xmx%1G").arg(resources.ramGb),
            QString("-XX:ActiveProcessorCount=%1").arg(resources.cpus)};
}

QString ServerManager::publicAddress(const QString& name) const
{
    return m_addresses.value(name);
}

void ServerManager::sharedAt(const QString& name, const QString& address)
{
    if (!isRunning(name))
        return;
    m_addresses.insert(name, address);
    m_playit->startAgent();
    append(name, tr("[Siftium] Shared online with playit.gg, players can join "
                    "at %1\n")
                     .arg(address));
    emit stateChanged(name);
}

void ServerManager::stop(const QString& name)
{
    sendCommand(name, "stop");
}

void ServerManager::sendCommand(const QString& name, const QString& command)
{
    if (auto process = m_processes.value(name))
    {
        append(name, "> " + command + "\n");
        process->write((command + "\n").toUtf8());
    }
}

QString ServerManager::removeServer(const QString& name)
{
    if (!servers().contains(name))
        return tr("Server '%1' does not exist.").arg(name);

    // Windows refuses to delete files a running server still has open, so
    // shut it down first, the same way the destructor does.
    if (auto process = m_processes.value(name))
    {
        process->write("stop\n");
        if (!process->waitForFinished(30000))
        {
            process->kill();
            process->waitForFinished(5000);
        }
    }

    auto dir = serverDir(name);
    if (!FS::deletePath(dir))
        return tr("Could not delete the folder:\n%1\n\nClose anything that "
                  "has files in it open and try again.")
            .arg(dir);

    // stopped() already cleaned up if the server was running; these are
    // harmless otherwise and cover a server that was never started.
    m_logs.remove(name);
    m_addresses.remove(name);
    m_players.remove(name);
    m_started.remove(name);
    m_partialLines.remove(name);
    emit stateChanged(name);
    return {};
}

// Java .properties escapes, as written by Properties.store().
static QString unescapeProperty(const QString& text)
{
    QString result;
    for (qsizetype i = 0; i < text.size(); ++i)
    {
        if (text[i] != '\\' || i + 1 >= text.size())
        {
            result += text[i];
            continue;
        }
        auto c = text[++i];
        if (c == 'u' && i + 4 < text.size())
        {
            bool ok = false;
            auto code = text.mid(i + 1, 4).toUShort(&ok, 16);
            if (ok)
            {
                result += QChar(code);
                i += 4;
                continue;
            }
        }
        result += c == 't' ? QChar('\t') : c == 'n' ? QChar('\n') : c;
    }
    return result;
}

static QString escapePropertyValue(const QString& value)
{
    QString result;
    for (qsizetype i = 0; i < value.size(); ++i)
    {
        auto c = value[i];
        if (c == '\n')
            result += "\\n";
        else if (c == '\t')
            result += "\\t";
        else
        {
            if (c == '\\' || c == ':' || c == '=' || c == '#' || c == '!' ||
                (c == ' ' && i == 0))
                result += '\\';
            result += c;
        }
    }
    return result;
}

// shortcut: one key=value per line, no line continuations; Minecraft never
// writes those in server.properties.
static bool splitProperty(const QString& line, QString* key, QString* value)
{
    auto trimmed = line.trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith('#') || trimmed.startsWith('!'))
        return false;
    qsizetype sep = -1;
    for (qsizetype i = 0; i < trimmed.size(); ++i)
    {
        if (trimmed[i] == '\\')
            ++i;
        else if (trimmed[i] == '=' || trimmed[i] == ':')
        {
            sep = i;
            break;
        }
    }
    *key = unescapeProperty(sep < 0 ? trimmed : trimmed.left(sep).trimmed());
    *value = sep < 0 ? QString()
                     : unescapeProperty(trimmed.mid(sep + 1).trimmed());
    return true;
}

QList<QPair<QString, QString>> parseProperties(const QString& text)
{
    QList<QPair<QString, QString>> result;
    QString key, value;
    for (auto& line : text.split('\n'))
    {
        if (splitProperty(line, &key, &value))
            result.append({key, value});
    }
    return result;
}

QString updateProperties(const QString& text,
                         const QList<QPair<QString, QString>>& values)
{
    QHash<QString, QString> pending;
    QStringList order;
    for (auto& [key, value] : values)
    {
        if (!pending.contains(key))
            order << key;
        pending.insert(key, value);
    }

    QString normalized = text;
    normalized.remove('\r');
    QStringList lines = normalized.split('\n');
    if (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    QString key, value;
    for (auto& line : lines)
    {
        if (splitProperty(line, &key, &value) && pending.contains(key))
            line = key + "=" + escapePropertyValue(pending.take(key));
    }
    for (auto& key : order)
    {
        if (pending.contains(key))
            lines << key + "=" + escapePropertyValue(pending.take(key));
    }
    return lines.join('\n') + '\n';
}

ServerDownload parseServerDownload(const QByteArray& versionJson)
{
    auto root = QJsonDocument::fromJson(versionJson).object();
    ServerDownload result;
    result.jarUrl = root.value("downloads")
                        .toObject()
                        .value("server")
                        .toObject()
                        .value("url")
                        .toString();
    result.sha1 = root.value("downloads")
                      .toObject()
                      .value("server")
                      .toObject()
                      .value("sha1")
                      .toString();
    result.javaMajor =
        root.value("javaVersion").toObject().value("majorVersion").toInt(8);
    return result;
}

static JavaRuntime::Provider preferredProvider()
{
    return JavaRuntime::providerFromId(
               APPLICATION->settings()->get("AutomaticJavaProvider").toString())
        .value_or(JavaRuntime::Provider::Mojang);
}

QString javaForMajor(int major)
{
    auto settings = APPLICATION->settings();
    if (settings->get("AutomaticJava").toBool())
    {
        if (auto runtime = JavaRuntime::findInstalled({major}, preferredProvider()))
            return runtime->javaPath;
    }
    auto configured = settings->get("JavaPath").toString();
    return configured.isEmpty() ? "java" : configured;
}

CreateServerTask::CreateServerTask(QString dir, QString versionId,
                                   QString versionJsonUrl, LoaderSetup loader)
    : m_dir(std::move(dir)),
      m_versionId(std::move(versionId)),
      m_versionJsonUrl(std::move(versionJsonUrl)),
      m_loader(std::move(loader))
{
}

void CreateServerTask::executeTask()
{
    if (QFileInfo::exists(m_dir))
    {
        emitFailed(tr("A server with this name already exists."));
        return;
    }
    setStatus(tr("Fetching Minecraft %1 server info...").arg(m_versionId));
    auto job = NetJob::Ptr(
        new NetJob("Server version info", APPLICATION->network()));
    job->addNetAction(
        Net::Download::makeByteArray(QUrl(m_versionJsonUrl), m_data.get()));
    runJob(job, &CreateServerTask::versionFetched);
}

void CreateServerTask::runJob(NetJob::Ptr job, void (CreateServerTask::*next)())
{
    m_job = job;
    connect(job.get(), &Task::progress, this, &Task::setProgress);
    connect(job.get(), &Task::succeeded, this, next);
    connect(job.get(), &Task::failed, this, &CreateServerTask::fail);
    job->start();
}

void CreateServerTask::versionFetched()
{
    m_download = parseServerDownload(*m_data);
    if (m_download.jarUrl.isEmpty())
    {
        fail(tr("Minecraft %1 has no official server download.")
                 .arg(m_versionId));
        return;
    }
    if (!FS::ensureFolderPathExists(m_dir))
    {
        fail(tr("Could not create the folder %1").arg(m_dir));
        return;
    }
    setStatus(tr("Downloading Minecraft %1 server...").arg(m_versionId));
    auto job = NetJob::Ptr(new NetJob("Server jar", APPLICATION->network()));
    auto download = Net::Download::makeFile(
        QUrl(m_download.jarUrl), FS::PathCombine(m_dir, "server.jar"));
    if (!m_download.sha1.isEmpty())
        download->addValidator(new Net::ChecksumValidator(
            QCryptographicHash::Sha1, QByteArray::fromHex(m_download.sha1.toLatin1())));
    job->addNetAction(download);
    runJob(job, &CreateServerTask::jarDownloaded);
}

void CreateServerTask::jarDownloaded()
{
    // Loader installers run on Java, so it is installed before them.
    auto settings = APPLICATION->settings();
    if (!settings->get("AutomaticJava").toBool() ||
        JavaRuntime::findInstalled({m_download.javaMajor}, preferredProvider()))
    {
        installLoader();
        return;
    }

    setStatus(tr("Installing Java %1...").arg(m_download.javaMajor));
    m_javaTask.reset(new JavaRuntime::InstallTask(preferredProvider(),
                                                  {m_download.javaMajor}));
    connect(m_javaTask.get(), &Task::progress, this, &Task::setProgress);
    connect(m_javaTask.get(), &Task::finished, this,
            [this]
            {
                // Falls back to the Java from the settings if this failed.
                if (!m_javaTask->wasSuccessful())
                    logWarning(tr("Could not install Java %1: %2")
                                   .arg(m_download.javaMajor)
                                   .arg(m_javaTask->failReason()));
                installLoader();
            });
    m_javaTask->start();
}

void CreateServerTask::installLoader()
{
    auto& loader = m_loader.loader;
    auto& version = m_loader.loaderVersion;
    if (loader.isEmpty())
    {
        finish();
        return;
    }
    if (loader == "fabric" || loader == "quilt")
    {
        setStatus(tr("Fetching %1 installer info...").arg(loader));
        m_data->clear();
        QString url = loader == "fabric" ? "https://meta.fabricmc.net/v2/versions/installer"
                                         : "https://meta.quiltmc.org/v3/versions/installer";
        auto job = NetJob::Ptr(new NetJob("Loader installers", APPLICATION->network()));
        job->addNetAction(Net::Download::makeByteArray(QUrl(url), m_data.get()));
        runJob(job, &CreateServerTask::installerListFetched);
        return;
    }

    // shortcut: Forge before 1.13 uses other Maven names (e.g.
    // 1.7.10-10.13.4.1614-1.7.10) and fails to download; add them if asked.
    QString url;
    if (loader == "forge")
        url = QString("https://maven.minecraftforge.net/net/minecraftforge/forge/%1-%2/forge-%1-%2-installer.jar")
                  .arg(m_versionId, version);
    else if (m_versionId == "1.20.1")  // NeoForge's first release kept Forge's name
        url = QString("https://maven.neoforged.net/releases/net/neoforged/forge/1.20.1-%1/forge-1.20.1-%1-installer.jar")
                  .arg(version);
    else
        url = QString("https://maven.neoforged.net/releases/net/neoforged/neoforge/%1/neoforge-%1-installer.jar")
                  .arg(version);
    m_installer = loader + "-installer.jar";
    setStatus(tr("Downloading the %1 %2 installer...").arg(loader, version));
    auto job = NetJob::Ptr(new NetJob("Loader installer", APPLICATION->network()));
    job->addNetAction(Net::Download::makeFile(QUrl(url), FS::PathCombine(m_dir, m_installer)));
    runJob(job, &CreateServerTask::runInstaller);
}

void CreateServerTask::installerListFetched()
{
    auto installer = parseLatestInstaller(*m_data);
    if (installer.isEmpty())
    {
        fail(tr("Could not find a %1 installer version.").arg(m_loader.loader));
        return;
    }
    if (m_loader.loader == "quilt")
    {
        m_installer = "quilt-installer.jar";
        auto url = QString("https://maven.quiltmc.org/repository/release/org/quiltmc/quilt-installer/%1/quilt-installer-%1.jar")
                       .arg(installer);
        setStatus(tr("Downloading the Quilt installer..."));
        auto job = NetJob::Ptr(new NetJob("Quilt installer", APPLICATION->network()));
        job->addNetAction(Net::Download::makeFile(QUrl(url), FS::PathCombine(m_dir, m_installer)));
        runJob(job, &CreateServerTask::runInstaller);
        return;
    }

    setStatus(tr("Downloading Fabric %1 server...").arg(m_loader.loaderVersion));
    auto url = QString("https://meta.fabricmc.net/v2/versions/loader/%1/%2/%3/server/jar")
                   .arg(m_versionId, m_loader.loaderVersion, installer);
    auto job = NetJob::Ptr(new NetJob("Fabric server", APPLICATION->network()));
    job->addNetAction(Net::Download::makeFile(QUrl(url), FS::PathCombine(m_dir, FABRIC_JAR)));
    runJob(job, &CreateServerTask::copyMods);
}

void CreateServerTask::runInstaller()
{
    QStringList args{"-jar", m_installer};
    if (m_loader.loader == "quilt")
        args << "install" << "server" << m_versionId << m_loader.loaderVersion
             << "--install-dir=.";
    else
        args << "--installServer";

    setStatus(tr("Installing %1 %2 (this can take a few minutes)...")
                  .arg(m_loader.loader, m_loader.loaderVersion));
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_dir);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_process, &QProcess::finished, this,
            [this](int code, QProcess::ExitStatus status)
            {
                auto output = QString::fromLocal8Bit(m_process->readAll());
                m_process->deleteLater();
                m_process = nullptr;
                bool failed = status != QProcess::NormalExit || code != 0;
                // Library downloads time out now and then; a second run
                // reuses what the first one downloaded.
                if (failed && !m_installerRetried)
                {
                    m_installerRetried = true;
                    runInstaller();
                    return;
                }
                if (failed)
                {
                    auto lines = output.trimmed().split('\n');
                    fail(tr("The %1 installer failed:\n%2")
                             .arg(m_loader.loader,
                                  lines.mid(qMax(0, lines.size() - 5)).join('\n')));
                    return;
                }
                QFile::remove(FS::PathCombine(m_dir, m_installer));
                QFile::remove(FS::PathCombine(m_dir, m_installer + ".log"));
                copyMods();
            });
    connect(m_process, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error)
            {
                if (error == QProcess::FailedToStart)
                    fail(tr("Could not start Java: %1").arg(m_process->errorString()));
            });
    m_process->start(javaForMajor(m_download.javaMajor), args);
}

void CreateServerTask::copyMods()
{
    try
    {
        if (m_loader.loader == "fabric")
            FS::write(FS::PathCombine(m_dir, "fabric-server-launcher.properties"),
                      "serverJar=server.jar\n");
        auto mods = FS::PathCombine(m_dir, "mods");
        if (!FS::ensureFolderPathExists(mods))
            throw Exception(tr("Could not create the folder %1").arg(mods));
        for (auto& jar : serverModFiles(m_loader.modsDir, m_loader.loader))
            if (!QFile::copy(FS::PathCombine(m_loader.modsDir, jar),
                             FS::PathCombine(mods, jar)))
                throw Exception(tr("Could not copy the mod %1").arg(jar));
    }
    catch (const Exception& e)
    {
        fail(e.cause());
        return;
    }
    finish();
}

void CreateServerTask::finish()
{
    try
    {
        FS::write(FS::PathCombine(m_dir, "eula.txt"), "eula=true\n");
        QJsonObject metadata{{"version", m_versionId},
                             {"javaMajor", m_download.javaMajor}};
        if (!m_loader.loader.isEmpty())
        {
            metadata["loader"] = m_loader.loader;
            metadata["loaderVersion"] = m_loader.loaderVersion;
        }
        FS::write(FS::PathCombine(m_dir, METADATA_FILE),
                  QJsonDocument(metadata).toJson());
    }
    catch (const Exception& e)
    {
        fail(e.cause());
        return;
    }
    emitSucceeded();
}

void CreateServerTask::fail(const QString& reason)
{
    FS::deletePath(m_dir);
    emitFailed(reason);
}
