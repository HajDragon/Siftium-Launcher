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

#include "ServersBridge.h"
#include "servers/Tailscale.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <mmsystem.h>
#endif

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QThread>

#include "Application.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "SystemInformation.h"
#include "net/Download.h"
#include "net/NetJob.h"
#include "servers/PlayitManager.h"
#include "servers/ServerManager.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "ui/dialogs/ProgressDialog.h"

static const QString VERSION_MANIFEST =
    "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";

// Plays one of the bundled sounds (:/branding/<file>). MCI plays mp3 without
// QtMultimedia, which Siftium doesn't ship, but needs a real file, so the
// resource is copied to the temp folder first.
// shortcut: no sound on Linux/macOS, add QtMultimedia or a helper when needed.
static void playSound(const QString& file)
{
#ifdef Q_OS_WIN
    QFile resource(":/branding/" + file);
    QFileInfo info(QDir::temp().filePath("siftium-" + file));
    if (info.size() != resource.size())
    {
        QFile::remove(info.absoluteFilePath());
        if (!resource.copy(info.absoluteFilePath()))
            return;
        // Resource copies are read-only, which would block the next update.
        QFile::setPermissions(info.absoluteFilePath(),
                              QFile::ReadOwner | QFile::WriteOwner);
    }
    auto path = QDir::toNativeSeparators(info.absoluteFilePath());
    mciSendStringW(L"close siftium_sound", nullptr, 0, nullptr);
    auto open = QString("open \"%1\" type mpegvideo alias siftium_sound")
                    .arg(path);
    auto error = mciSendStringW(reinterpret_cast<LPCWSTR>(open.utf16()),
                                nullptr, 0, nullptr);
    if (error == 0)
        error = mciSendStringW(L"play siftium_sound", nullptr, 0, nullptr);
    if (error != 0)
        qWarning() << "Could not play" << path << "MCI error" << error;
    else
        qDebug() << "Playing" << path;
#else
    Q_UNUSED(file);
#endif
}

ServersBridge::ServersBridge(ServerManager* manager, QWidget* dialogParent)
    : QObject(dialogParent), m_manager(manager), m_parent(dialogParent)
{
    connect(m_manager, &ServerManager::stateChanged, this,
            &ServersBridge::listChanged);
    connect(m_manager, &ServerManager::logAppended, this,
            &ServersBridge::logAppended);
    // Real events, not button presses: "Done" in the log, and the process end.
    connect(m_manager, &ServerManager::serverReady, this,
            [] { playSound("server-on.mp3"); });
    connect(m_manager, &ServerManager::serverStopped, this,
            [] { playSound("server-off.mp3"); });
}

static QVariantMap toMap(const ServerResources& r)
{
    return {{"preset", r.preset},
            {"ramGb", r.ramGb},
            {"cpus", r.cpus},
            {"storageGb", r.storageGb}};
}

QVariantList ServersBridge::presets() const
{
    QVariantList result;
    for (auto& preset : resourcePresets())
        result << toMap(preset);
    return result;
}

QVariantMap ServersBridge::machine() const
{
    return {{"ramGb", int((SystemInformation::getSystemMemoryInMiB() + 512) / 1024)},
            {"cpus", QThread::idealThreadCount()}};
}

void ServersBridge::setResources(const QString& name, int ramGb, int cpus,
                                 int storageGb)
{
    m_manager->setResources(name, {"", ramGb, cpus, storageGb});
    emit listChanged();
}

double ServersBridge::diskUsage(const QString& name) const
{
    return m_manager->diskUsage(name) / double(1 << 30);
}

QVariantList ServersBridge::list() const
{
    QVariantList result;
    for (auto& name : m_manager->servers())
    {
        int maxPlayers = m_manager->property(name, "max-players", "20").toInt();
        auto started = m_manager->startedAt(name);
        result << QVariantMap{
            {"name", name},
            {"version", m_manager->version(name)},
            {"loader", m_manager->metadata(name).value("loader").toString()},
            {"port", m_manager->port(name)},
            {"running", m_manager->isRunning(name)},
            {"shared", m_manager->sharesOnline(name)},
            {"tailscale", m_manager->sharesOnTailscale(name)},
            {"address", m_manager->publicAddress(name)},
            {"resources", toMap(m_manager->resources(name))},
            {"players", m_manager->players(name)},
            {"maxPlayers", maxPlayers},
            {"startedAt", started.isValid() ? started.toMSecsSinceEpoch() : 0},
        };
    }
    return result;
}

QString ServersBridge::pixelFont() const
{
    // Minecrafter is free for personal use only, so it is not shipped: the
    // user can drop it in <data dir>/fonts and the UI picks it up. Otherwise
    // the bundled Silkscreen (SIL OFL) is used, so release builds still get
    // a pixel font.
    QDir fonts("fonts");
    for (auto& file : fonts.entryList({"*.ttf", "*.otf"}, QDir::Files))
    {
        if (file.contains("minecrafter", Qt::CaseInsensitive))
            return QUrl::fromLocalFile(fonts.absoluteFilePath(file)).toString();
    }
    return QStringLiteral("qrc:/fonts/Silkscreen-Bold.ttf");
}

QString ServersBridge::log(const QString& name) const
{
    return m_manager->log(name);
}

void ServersBridge::start(const QString& name)
{
    QString address;
    if (m_manager->sharesOnline(name))
    {
        QString error;
        address = shareOnline(name, &error);
        if (address.isEmpty())
        {
            auto answer = QMessageBox::question(
                m_parent, tr("Servers"),
                tr("Could not share the server online:\n%1\n\n"
                   "Start it for your network only?")
                    .arg(error));
            if (answer != QMessageBox::Yes)
                return;
        }
    }

    auto error = m_manager->start(name);
    if (!error.isEmpty())
    {
        QMessageBox::warning(m_parent, tr("Servers"), error);
        return;
    }
    if (!address.isEmpty())
        m_manager->sharedAt(name, address);
}

void ServersBridge::stop(const QString& name)
{
    m_manager->stop(name);
}

void ServersBridge::command(const QString& name, const QString& command)
{
    m_manager->sendCommand(name, command);
}

void ServersBridge::openFolder(const QString& name)
{
    DesktopServices::openPath(m_manager->serverDir(name));
}

void ServersBridge::copy(const QString& text)
{
    QGuiApplication::clipboard()->setText(text);
}

void ServersBridge::setShared(const QString& name, bool share)
{
    m_manager->setSharesOnline(name, share);
    emit listChanged();
}

void ServersBridge::linkAgain()
{
    QString error;
    if (linkPlayit(&error, true))
        QMessageBox::information(
            m_parent, tr("Share online"),
            tr("Siftium is linked to playit.gg. Start a shared server to get "
               "its public address."));
    else if (!error.isEmpty())
        QMessageBox::warning(m_parent, tr("Share online"), error);
}

void ServersBridge::setTailscale(const QString& name, bool share)
{
    m_manager->setSharesOnTailscale(name, share);
    emit listChanged();
    if (share)
        refreshTailscale();
}

void ServersBridge::refreshTailscale()
{
    auto exe = Tailscale::executable();
    if (exe.isEmpty())
    {
        m_tailscale = {{"state", "missing"}};
        emit tailscaleChanged();
        return;
    }
    auto process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process] {
        process->deleteLater();
        auto status = Tailscale::parseStatus(process->readAllStandardOutput());
        static const char* states[] = {"missing", "notRunning", "needsLogin",
                                       "ready"};
        m_tailscale = {{"state", states[int(status.state)]},
                       {"ip", status.ip},
                       {"dnsName", status.dnsName}};
        emit tailscaleChanged();
    });
    connect(process, &QProcess::errorOccurred, this,
            [this, process](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;
                process->deleteLater();
                m_tailscale = {{"state", "missing"}};
                emit tailscaleChanged();
            });
    process->start(exe, {"status", "--json"});
}

QVariantList ServersBridge::properties(const QString& name) const
{
    QVariantList result;
    QFile file(m_manager->propertiesPath(name));
    if (!file.open(QIODevice::ReadOnly))
        return result;
    for (auto& [key, value] : parseProperties(QString::fromUtf8(file.readAll())))
        result << QVariantMap{{"key", key}, {"value", value}};
    return result;
}

bool ServersBridge::saveProperties(const QString& name,
                                   const QVariantList& values)
{
    QFile file(m_manager->propertiesPath(name));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    auto text = QString::fromUtf8(file.readAll());
    file.close();

    QList<QPair<QString, QString>> pairs;
    for (auto& value : values)
    {
        auto map = value.toMap();
        pairs.append({map.value("key").toString(), map.value("value").toString()});
    }
    try
    {
        FS::write(m_manager->propertiesPath(name),
                  updateProperties(text, pairs).toUtf8());
    }
    catch (const Exception& e)
    {
        QMessageBox::warning(m_parent, tr("Server properties"), e.cause());
        return false;
    }
    emit listChanged();
    return true;
}

bool ServersBridge::runTask(Task* raw, QString* error)
{
    std::unique_ptr<Task> task(raw);
    ProgressDialog progress(m_parent);
    progress.execWithTask(task.get());
    if (!task->wasSuccessful())
        *error = task->failReason().isEmpty() ? tr("Cancelled.")
                                              : task->failReason();
    return task->wasSuccessful();
}

bool ServersBridge::linkPlayit(QString* error, bool again)
{
    auto playit = m_manager->playit();
    if (!playit->isInstalled() && !runTask(playit->makeInstallTask(), error))
        return false;
    auto text =
        again ? tr("Your browser will open playit.gg: sign in and approve "
                   "Siftium to link it again. This replaces the current link.")
              : tr("To share servers online, Siftium links to a free playit.gg "
                   "account. Your browser will open playit.gg: sign in or "
                   "create an account and approve Siftium. This is needed only "
                   "once.");
    auto answer = QMessageBox::information(m_parent, tr("Share online"), text,
                                           QMessageBox::Ok |
                                               QMessageBox::Cancel);
    if (answer != QMessageBox::Ok)
    {
        *error = again ? QString() : tr("No playit.gg account is linked.");
        return false;
    }
    return runTask(playit->makeLinkTask(), error);
}

QString ServersBridge::shareOnline(const QString& name, QString* error)
{
    auto playit = m_manager->playit();
    if (!playit->isInstalled() && !runTask(playit->makeInstallTask(), error))
        return {};
    if (!playit->isLinked() && !linkPlayit(error, false))
        return {};

    for (bool retried = false;; retried = true)
    {
        std::unique_ptr<Task> raw(
            playit->makeTunnelTask(m_manager->port(name)));
        auto tunnel = static_cast<PlayitTunnelTask*>(raw.get());
        ProgressDialog progress(m_parent);
        progress.execWithTask(tunnel);
        if (tunnel->wasSuccessful())
            return tunnel->address();
        *error = tunnel->failReason();

        // playit.gg revokes keys, e.g. when the agent is removed online.
        bool rejected = error->contains("InvalidAgentKey") ||
                        error->contains("\"auth\"");
        if (retried || !rejected)
            return {};
        auto answer = QMessageBox::question(
            m_parent, tr("Share online"),
            tr("playit.gg no longer accepts Siftium's link. Link it again?"));
        if (answer != QMessageBox::Yes || !linkPlayit(error, true))
            return {};
    }
}

bool ServersBridge::loadVersions()
{
    if (!m_versions.isEmpty())
        return true;

    auto data = std::make_shared<QByteArray>();
    auto job = NetJob::Ptr(
        new NetJob("Minecraft version list", APPLICATION->network()));
    job->addNetAction(
        Net::Download::makeByteArray(QUrl(VERSION_MANIFEST), data.get()));
    ProgressDialog progress(m_parent);
    progress.execWithTask(job.get());
    if (!job->wasSuccessful())
    {
        QMessageBox::warning(m_parent, tr("Servers"),
                             tr("Could not load the Minecraft version list: %1")
                                 .arg(job->failReason()));
        return false;
    }

    auto versions =
        QJsonDocument::fromJson(*data).object().value("versions").toArray();
    for (const auto& value : versions)
    {
        auto version = value.toObject();
        auto id = version.value("id").toString();
        auto url = version.value("url").toString();
        if (version.value("type").toString() == "release")
            m_versions.append({id, url});
        else
            m_otherVersions.insert(id, url);
    }
    return !m_versions.isEmpty();
}

bool ServersBridge::removeServer(const QString& name)
{
    auto text = tr("Delete \"%1\"?\n\nThis permanently deletes the server's "
                   "folder, including its world and every player's progress. "
                   "This cannot be undone.")
                    .arg(name);
    if (m_manager->isRunning(name))
        text += tr("\n\nThe server is running and will be stopped first.");

    auto answer = QMessageBox::warning(m_parent, tr("Delete server"), text,
                                       QMessageBox::Yes | QMessageBox::No,
                                       QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return false;

    auto error = m_manager->removeServer(name);
    if (!error.isEmpty())
    {
        QMessageBox::warning(m_parent, tr("Delete server"), error);
        return false;
    }
    emit listChanged();
    return true;
}

QString ServersBridge::createServer()
{
    if (!loadVersions())
        return {};

    QDialog form(m_parent);
    form.setWindowTitle(tr("New server"));
    auto name = new QLineEdit(&form);
    name->setPlaceholderText(tr("My Server"));
    auto version = new QComboBox(&form);
    for (auto& v : m_versions)
        version->addItem(v.first, v.second);
    // Modded instances whose Minecraft version has a server download.
    auto modsFrom = new QComboBox(&form);
    modsFrom->addItem(tr("None (vanilla)"));
    auto instances = APPLICATION->instances();
    for (int i = 0; i < instances->count(); i++)
    {
        auto mc = std::dynamic_pointer_cast<MinecraftInstance>(instances->at(i));
        if (!mc)
            continue;
        auto profile = mc->getPackProfile();
        // Profiles load lazily; read it from disk like the status bar does.
        if (profile->getComponentVersion("net.minecraft").isEmpty())
            profile->reload(Net::Mode::Offline);
        static const QList<std::array<QString, 3>> LOADERS{
            {"fabric", "net.fabricmc.fabric-loader", "Fabric"},
            {"quilt", "org.quiltmc.quilt-loader", "Quilt"},
            {"forge", "net.minecraftforge", "Forge"},
            {"neoforge", "net.neoforged.neoforge", "NeoForge"},
        };
        auto mcVersion = profile->getComponentVersion("net.minecraft");
        // Snapshots aren't in the list; add the ones instances use.
        if (version->findText(mcVersion) < 0 && m_otherVersions.contains(mcVersion))
            version->addItem(mcVersion, m_otherVersions.value(mcVersion));
        if (version->findText(mcVersion) < 0)
            continue;
        for (auto& [loader, uid, title] : LOADERS)
        {
            auto loaderVersion = profile->getComponentVersion(uid);
            if (loaderVersion.isEmpty())
                continue;
            modsFrom->addItem(tr("%1 (%2, %3)").arg(mc->name(), title, mcVersion),
                              QStringList{mcVersion, loader, loaderVersion, mc->modsRoot()});
            break;
        }
    }
    connect(modsFrom, &QComboBox::currentIndexChanged, &form,
            [=]
            {
                auto data = modsFrom->currentData().toStringList();
                if (!data.isEmpty())
                    version->setCurrentIndex(version->findText(data[0]));
                version->setEnabled(data.isEmpty());
            });
    auto eula = new QCheckBox(tr("I agree to the Minecraft EULA"), &form);
    auto eulaLink = new QLabel(
        "<a href=\"https://www.minecraft.net/eula\">minecraft.net/eula</a>",
        &form);
    eulaLink->setOpenExternalLinks(true);
    auto box = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &form);
    auto layout = new QFormLayout(&form);
    layout->addRow(tr("Name:"), name);
    layout->addRow(tr("Mods from:"), modsFrom);
    layout->addRow(tr("Version:"), version);
    layout->addRow(eula, eulaLink);
    layout->addRow(box);

    auto validate = [&]
    {
        auto text = name->text().trimmed();
        bool ok = ServerManager::isValidName(text) &&
                  !m_manager->servers().contains(text, Qt::CaseInsensitive) &&
                  eula->isChecked();
        box->button(QDialogButtonBox::Ok)->setEnabled(ok);
    };
    connect(name, &QLineEdit::textChanged, &form, validate);
    connect(eula, &QCheckBox::toggled, &form, validate);
    connect(box, &QDialogButtonBox::accepted, &form, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &form, &QDialog::reject);
    validate();
    if (form.exec() != QDialog::Accepted)
        return {};

    auto serverName = name->text().trimmed();
    auto loader = modsFrom->currentData().toStringList();
    CreateServerTask task(m_manager->serverDir(serverName),
                          version->currentText(),
                          version->currentData().toString(),
                          loader.isEmpty() ? LoaderSetup{}
                                           : LoaderSetup{loader[1], loader[2], loader[3]});
    ProgressDialog progress(m_parent);
    progress.execWithTask(&task);
    if (!task.wasSuccessful())
    {
        QMessageBox::warning(m_parent, tr("Servers"),
                             tr("Could not create the server: %1")
                                 .arg(task.failReason()));
        return {};
    }

    emit listChanged();
    return serverName;
}
