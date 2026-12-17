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

#include "FriendsBridge.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <memory>

#include "Application.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "friends/FriendsClient.h"
#include "friends/ServersDat.h"
#include "meta/Index.h"
#include "meta/Version.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "minecraft/launch/MinecraftServerTarget.h"
#include "minecraft/mod/Mod.h"
#include "minecraft/mod/ModFolderModel.h"
#include "ModDownloadTask.h"
#include "modplatform/EnsureMetadataTask.h"
#include "modplatform/flame/FlameAPI.h"
#include "modplatform/flame/FlameModIndex.h"
#include "modplatform/modrinth/ModrinthPackIndex.h"
#include "net/Download.h"
#include "net/NetJob.h"
#include "settings/SettingsObject.h"
#include "tasks/ConcurrentTask.h"
#include "tasks/SequentialTask.h"
#include "ui/dialogs/ProgressDialog.h"

namespace
{

const QString AVATAR_FILE = "friends/avatar.png";

struct LoaderInfo
{
    QString minecraft;
    QString loader;  // "", fabric, quilt, forge, neoforge
    QString loaderVersion;
};

const QList<std::array<QString, 2>>& loaderUids()
{
    static const QList<std::array<QString, 2>> LOADERS{
        {"fabric", "net.fabricmc.fabric-loader"},
        {"quilt", "org.quiltmc.quilt-loader"},
        {"forge", "net.minecraftforge"},
        {"neoforge", "net.neoforged.neoforge"},
    };
    return LOADERS;
}

QString uidOfLoader(const QString& loader)
{
    for (auto& [name, uid] : loaderUids())
        if (name == loader)
            return uid;
    return {};
}

LoaderInfo loaderOf(MinecraftInstance* mc)
{
    LoaderInfo info;
    auto profile = mc->getPackProfile();
    // Profiles load lazily; read it from disk like the status bar does.
    if (profile->getComponentVersion("net.minecraft").isEmpty())
        profile->reload(Net::Mode::Offline);
    info.minecraft = profile->getComponentVersion("net.minecraft");
    for (auto& [name, uid] : loaderUids())
    {
        auto version = profile->getComponentVersion(uid);
        if (!version.isEmpty())
        {
            info.loader = name;
            info.loaderVersion = version;
            break;
        }
    }
    return info;
}

MinecraftInstance* instanceById(const QString& id)
{
    auto inst = APPLICATION->instances()->getInstanceById(id);
    return dynamic_cast<MinecraftInstance*>(inst.get());
}

QStringList namesOf(const QList<ModManifest::Mod>& mods)
{
    QStringList out;
    for (const auto& mod : mods)
        out << mod.name;
    return out;
}

/** A downloadable copy of a friend's mod. */
struct ResolvedMod
{
    ModManifest::Mod mod;
    ModPlatform::IndexedPack pack;
    ModPlatform::IndexedVersion version;
};

QString slugFor(const ModManifest::Mod& mod)
{
    QString slug = mod.name.toLower();
    slug.replace(QRegularExpression("[^a-z0-9]+"), "-");
    slug.remove(QRegularExpression("^-+|-+$"));
    return slug.isEmpty() ? mod.project : slug;
}

}  // namespace

FriendsBridge::FriendsBridge(FriendsClient* client, QWidget* dialogParent)
    : QObject(dialogParent), m_client(client), m_parent(dialogParent)
{
    connect(client, &FriendsClient::stateChanged, this, &FriendsBridge::stateChanged);
    connect(client, &FriendsClient::friendsChanged, this, &FriendsBridge::listChanged);
    connect(client, &FriendsClient::inviteReceived, this, &FriendsBridge::onInvite);
    connect(client, &FriendsClient::modSyncRequested, this, &FriendsBridge::onSyncRequested);
    connect(client, &FriendsClient::modSyncReplied, this, &FriendsBridge::onSyncReplied);
    connect(client, &FriendsClient::serviceError, this, &FriendsBridge::onServiceError);

    m_expiry.setInterval(15 * 1000);
    connect(&m_expiry, &QTimer::timeout, this, &FriendsBridge::dropExpiredInvites);
    m_noticeTimer.setSingleShot(true);
    m_noticeTimer.setInterval(6000);
    connect(&m_noticeTimer, &QTimer::timeout, this, [this] { setNotice({}); });
}

QString FriendsBridge::state() const
{
    return FriendsClient::stateName(m_client->state());
}

QString FriendsBridge::errorText() const
{
    return m_client->errorText();
}

QString FriendsBridge::myName() const
{
    return m_client->myName();
}

QString FriendsBridge::myUuid() const
{
    return m_client->myUuid();
}

QVariantList FriendsBridge::list() const
{
    return m_client->friends();
}

void FriendsBridge::setNotice(const QString& text)
{
    if (m_notice == text)
        return;
    m_notice = text;
    if (!text.isEmpty())
        m_noticeTimer.start();
    emit noticeChanged();
}

void FriendsBridge::reconnect()
{
    m_client->restart();
}

void FriendsBridge::addFriend(const QString& name)
{
    // A Java name or an Xbox gamertag (spaces and a #1234 suffix allowed).
    const QString trimmed = name.trimmed();
    static const QRegularExpression valid("^[^\\x00-\\x1f\\x7f]{1,32}$");
    if (!valid.match(trimmed).hasMatch())
    {
        setNotice(tr("Type a Minecraft name or an Xbox gamertag."));
        return;
    }
    m_client->addFriend(trimmed);
}

void FriendsBridge::accept(const QString& uuid)
{
    m_client->acceptFriend(uuid);
}

void FriendsBridge::remove(const QString& uuid)
{
    m_client->removeFriend(uuid);
}

void FriendsBridge::onServiceError(const QString& code, const QString& message,
                                   const QString& ref)
{
    if (!ref.isEmpty() && ref == m_sync.value("reqId").toString())
    {
        setSyncError(message);
        return;
    }
    Q_UNUSED(code)
    setNotice(message);
}

// ---------------------------------------------------------------------------
// Instances

QVariantList FriendsBridge::instances(const QString& minecraft,
                                      const QString& loader) const
{
    struct Row
    {
        QVariantMap map;
        bool match;
        qint64 played;
    };
    QList<Row> rows;
    auto list = APPLICATION->instances();
    for (int i = 0; i < list->count(); i++)
    {
        auto inst = list->at(i);
        auto mc = dynamic_cast<MinecraftInstance*>(inst.get());
        if (!mc)
            continue;
        auto info = loaderOf(mc);
        bool match = !minecraft.isEmpty() && info.minecraft == minecraft &&
                     (loader.isEmpty() || loader == "vanilla"
                          ? info.loader.isEmpty()
                          : info.loader == loader);
        rows.append({QVariantMap{{"id", inst->id()},
                                 {"name", inst->name()},
                                 {"minecraft", info.minecraft},
                                 {"loader", info.loader},
                                 {"match", match}},
                     match, inst->lastLaunch()});
    }
    std::stable_sort(rows.begin(), rows.end(),
                     [](const Row& a, const Row& b)
                     {
                         if (a.match != b.match)
                             return a.match;
                         return a.played > b.played;
                     });
    QVariantList out;
    for (const auto& row : rows)
        out << row.map;
    return out;
}

// ---------------------------------------------------------------------------
// Invites

QPair<QString, int> FriendsBridge::splitAddress(const QString& raw)
{
    QString address = raw.trimmed();
    static const QRegularExpression v6("^\\[([0-9A-Fa-f:.]+)\\](?::(\\d{1,5}))?$");
    static const QRegularExpression host(
        "^([A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?(?:\\.[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*)(?::(\\d{1,5}))?$");
    QString name;
    QString portText;
    auto m = v6.match(address);
    if (m.hasMatch())
    {
        name = "[" + m.captured(1) + "]";
        portText = m.captured(2);
    }
    else
    {
        m = host.match(address);
        if (!m.hasMatch() || m.captured(1).size() > 253)
            return {{}, 0};
        name = m.captured(1);
        portText = m.captured(2);
    }
    int port = portText.isEmpty() ? 25565 : portText.toInt();
    if (port < 1 || port > 65535)
        return {{}, 0};
    return {name, port};
}

bool FriendsBridge::invite(const QString& uuid, const QString& address,
                           const QString& serverName, const QString& minecraft,
                           const QString& loader)
{
    auto [host, port] = splitAddress(address);
    if (port == 0)
    {
        setNotice(tr("That doesn't look like a server address."));
        return false;
    }
    static const QStringList loaders{"", "vanilla", "fabric", "quilt", "forge", "neoforge"};
    m_client->sendInvite(uuid, host, port,
                         serverName.trimmed().isEmpty() ? host : serverName.trimmed(),
                         minecraft, loaders.contains(loader) ? loader : QString());
    setNotice(tr("Invite sent to %1.").arg(m_client->nameOf(uuid)));
    return true;
}

void FriendsBridge::onInvite(const QVariantMap& invite)
{
    // Anything the service relays is re-checked before it reaches the UI.
    auto [host, port] = splitAddress(invite.value("address").toString() + ":" +
                                     QString::number(invite.value("port").toInt()));
    if (port == 0)
        return;
    QVariantMap clean = invite;
    clean["address"] = host;
    clean["port"] = port;
    // One invite per friend: a newer one replaces the older.
    for (int i = m_invites.size() - 1; i >= 0; i--)
        if (m_invites[i].toMap().value("from") == invite.value("from"))
            m_invites.removeAt(i);
    m_invites.prepend(clean);
    m_expiry.start();
    emit invitesChanged();
    QApplication::alert(m_parent);
}

void FriendsBridge::dropExpiredInvites()
{
    qint64 now = QDateTime::currentSecsSinceEpoch();
    bool changed = false;
    for (int i = m_invites.size() - 1; i >= 0; i--)
        if (m_invites[i].toMap().value("expires").toLongLong() <= now)
        {
            m_invites.removeAt(i);
            changed = true;
        }
    if (m_invites.isEmpty())
        m_expiry.stop();
    if (changed)
        emit invitesChanged();
}

void FriendsBridge::dismissInvite(const QString& inviteId)
{
    for (int i = 0; i < m_invites.size(); i++)
        if (m_invites[i].toMap().value("id").toString() == inviteId)
        {
            m_invites.removeAt(i);
            emit invitesChanged();
            return;
        }
}

void FriendsBridge::join(const QString& inviteId, const QString& instanceId)
{
    QVariantMap invite;
    for (const auto& v : m_invites)
        if (v.toMap().value("id").toString() == inviteId)
            invite = v.toMap();
    if (invite.isEmpty())
        return;
    auto inst = APPLICATION->instances()->getInstanceById(instanceId);
    auto mc = dynamic_cast<MinecraftInstance*>(inst.get());
    if (!mc)
    {
        setNotice(tr("Pick an instance to play on."));
        return;
    }

    int port = invite.value("port").toInt();
    QString address = invite.value("address").toString();
    if (port != 25565)
        address += ":" + QString::number(port);

    // While the game runs it owns servers.dat; Join then only connects.
    if (!mc->isRunning())
    {
        QString name = tr("%1 (from %2)")
                           .arg(invite.value("serverName").toString(),
                                invite.value("fromName").toString());
        if (!ServersDat::addServer(mc->gameRoot(), name, address))
            qWarning() << "Friends: could not add" << address << "to the server list of" << mc->name();
    }

    auto target = std::make_shared<MinecraftServerTarget>(MinecraftServerTarget::parse(address));
    APPLICATION->launch(inst, true, false, nullptr, target);
    dismissInvite(inviteId);
}

// ---------------------------------------------------------------------------
// Mod sync, the side that shares

bool FriendsBridge::shareMods() const
{
    return APPLICATION->settings()->get("FriendsShareMods").toBool();
}

void FriendsBridge::setShareMods(bool share)
{
    APPLICATION->settings()->set("FriendsShareMods", share);
    emit settingsChanged();
}

QString FriendsBridge::sharedInstance() const
{
    return APPLICATION->settings()->get("FriendsSharedInstance").toString();
}

void FriendsBridge::setSharedInstance(const QString& id)
{
    APPLICATION->settings()->set("FriendsSharedInstance", id);
    emit settingsChanged();
}

QString FriendsBridge::instanceToShare() const
{
    auto chosen = sharedInstance();
    if (!chosen.isEmpty() && instanceById(chosen))
        return chosen;
    QString best;
    qint64 latest = -1;
    auto list = APPLICATION->instances();
    for (int i = 0; i < list->count(); i++)
    {
        auto inst = list->at(i);
        if (!dynamic_cast<MinecraftInstance*>(inst.get()))
            continue;
        if (inst->lastLaunch() > latest)
        {
            latest = inst->lastLaunch();
            best = inst->id();
        }
    }
    return best;
}

void FriendsBridge::onSyncRequested(const QString& from, const QString& fromName,
                                    const QString& reqId)
{
    if (!shareMods())
    {
        m_client->declineModSync(from, reqId, "disabled");
        return;
    }
    auto id = instanceToShare();
    if (id.isEmpty())
    {
        m_client->declineModSync(from, reqId, "no_instance");
        return;
    }
    setNotice(tr("%1 is copying your mods.").arg(fromName));
    sendManifest(from, reqId, id);
}

void FriendsBridge::sendManifest(const QString& to, const QString& reqId,
                                 const QString& instanceId)
{
    auto mc = instanceById(instanceId);
    if (!mc)
    {
        m_client->declineModSync(to, reqId, "no_instance");
        return;
    }
    const QString modsDir = mc->modsRoot();
    auto info = loaderOf(mc);
    const QString name = mc->name();
    auto reply = [this, to, reqId, modsDir, info, name]
    {
        ModManifest::Manifest m;
        m.instance = name.left(64);
        m.minecraft = info.minecraft;
        m.loader = info.loader;
        m.loaderVersion = info.loaderVersion;
        m.mods = ModManifest::scanModsFolder(modsDir);
        if (m.mods.size() > ModManifest::MAX_MODS)
            m.mods = m.mods.mid(0, ModManifest::MAX_MODS);
        m_client->replyModSync(to, reqId, ModManifest::toJson(m));
    };

    // Mods added by hand have no source yet; look them up by hash first so
    // the friend can download them too.
    auto files = ModManifest::filesWithoutMetadata(modsDir);
    if (files.isEmpty() || APPLICATION->settings()->get("ModMetadataDisabled").toBool())
    {
        reply();
        return;
    }
    auto mods = std::make_shared<QList<Mod::Ptr>>();
    QList<Mod*> raw;
    for (const auto& file : files)
    {
        Mod::Ptr mod(new Mod(QFileInfo(file)));
        mods->append(mod);
        raw.append(mod.get());
    }
    QDir indexDir(QDir(modsDir).filePath(".index"));
    auto failed = std::make_shared<QList<Mod*>>();
    auto seq = new SequentialTask(this, tr("Looking up mods"));
    auto modrinth = new EnsureMetadataTask(raw, indexDir, ModPlatform::Provider::MODRINTH);
    connect(modrinth, &EnsureMetadataTask::metadataFailed, this,
            [failed](Mod* mod) { failed->append(mod); });
    if (modrinth->getHashingTask())
        seq->addTask(modrinth->getHashingTask());
    seq->addTask(Task::Ptr(modrinth));
    auto finish = [seq, mods, reply] { seq->deleteLater(); reply(); };
    connect(seq, &Task::finished, this,
            [this, seq, failed, indexDir, mods, finish]
            {
                if (failed->isEmpty())
                {
                    finish();
                    return;
                }
                auto flame = new EnsureMetadataTask(*failed, indexDir, ModPlatform::Provider::FLAME);
                auto seq2 = new SequentialTask(this, tr("Looking up mods"));
                if (flame->getHashingTask())
                    seq2->addTask(flame->getHashingTask());
                seq2->addTask(Task::Ptr(flame));
                connect(seq2, &Task::finished, this, [seq2, finish] { seq2->deleteLater(); finish(); });
                seq2->start();
            });
    seq->start();
}

// ---------------------------------------------------------------------------
// Mod sync, the side that copies

void FriendsBridge::setSyncError(const QString& message)
{
    m_sync["status"] = "error";
    m_sync["message"] = message;
    emit syncChanged();
}

void FriendsBridge::requestSync(const QString& uuid)
{
    if (!m_client->isFriendOnline(uuid))
    {
        setNotice(tr("Mod sync needs your friend to be online."));
        return;
    }
    m_remote.reset();
    m_sync = QVariantMap{{"status", "waiting"},
                         {"friend", uuid},
                         {"friendName", m_client->nameOf(uuid)},
                         {"message", tr("Asking %1 for their mod list...").arg(m_client->nameOf(uuid))}};
    m_sync["reqId"] = m_client->requestModSync(uuid);
    emit syncChanged();
}

void FriendsBridge::onSyncReplied(const QString& from, const QString& fromName,
                                  const QString& reqId, const QJsonObject& manifest,
                                  const QString& error)
{
    if (m_sync.value("status") != "waiting" || reqId != m_sync.value("reqId").toString() ||
        from != m_sync.value("friend").toString())
        return;
    if (error == "disabled")
        return setSyncError(tr("%1 has turned off mod sharing.").arg(fromName));
    if (!error.isEmpty())
        return setSyncError(tr("%1 has no instance to share.").arg(fromName));
    m_remote = ModManifest::fromJson(manifest);
    if (!m_remote)
        return setSyncError(tr("%1's mod list couldn't be read.").arg(fromName));
    m_sync["status"] = "preview";
    m_sync["instance"] = m_remote->instance;
    m_sync["minecraft"] = m_remote->minecraft;
    m_sync["loader"] = m_remote->loader;
    m_sync["loaderVersion"] = m_remote->loaderVersion;
    m_sync["target"] = "new";
    updatePreview();
}

void FriendsBridge::setSyncTarget(const QString& target)
{
    if (!m_remote)
        return;
    m_sync["target"] = target;
    updatePreview();
}

void FriendsBridge::updatePreview()
{
    QString target = m_sync.value("target").toString();
    QList<ModManifest::Mod> local;
    QString warning;
    if (target != "new")
    {
        auto mc = instanceById(target);
        if (!mc)
        {
            m_sync["target"] = target = "new";
        }
        else
        {
            local = ModManifest::scanModsFolder(mc->modsRoot());
            auto info = loaderOf(mc);
            if (info.minecraft != m_remote->minecraft || info.loader != m_remote->loader)
                warning = tr("This instance runs %1 %2, your friend's runs %3 %4. The mods may not load.")
                              .arg(info.loader.isEmpty() ? "vanilla" : info.loader, info.minecraft,
                                   m_remote->loader.isEmpty() ? "vanilla" : m_remote->loader,
                                   m_remote->minecraft);
            if (mc->isRunning())
                warning = tr("Close this instance before changing its mods.");
        }
    }
    auto plan = ModManifest::compare(local, m_remote->mods);
    m_sync["add"] = namesOf(plan.add);
    m_sync["update"] = namesOf(plan.update);
    m_sync["disable"] = namesOf(plan.disable);
    m_sync["manual"] = namesOf(plan.manual);
    m_sync["same"] = plan.same;
    m_sync["warning"] = warning;
    m_sync["message"] = QString();
    emit syncChanged();
}

void FriendsBridge::closeSync()
{
    m_remote.reset();
    m_sync = QVariantMap{{"status", "idle"}};
    emit syncChanged();
}

bool FriendsBridge::runTask(Task* task, QString* error)
{
    ProgressDialog progress(m_parent);
    progress.execWithTask(task);
    if (!task->wasSuccessful() && error)
        *error = task->failReason().isEmpty() ? tr("Cancelled.") : task->failReason();
    return task->wasSuccessful();
}

void FriendsBridge::applySync()
{
    if (!m_remote || m_sync.value("status") != "preview")
        return;
    const QString target = m_sync.value("target").toString();
    MinecraftInstance* mc = target == "new" ? nullptr : instanceById(target);
    if (target != "new" && (!mc || mc->isRunning()))
        return setSyncError(tr("Close the instance before changing its mods."));

    auto local = mc ? ModManifest::scanModsFolder(mc->modsRoot()) : QList<ModManifest::Mod>{};
    auto plan = ModManifest::compare(local, m_remote->mods);
    // A mod the friend added by hand that we already have, but turned off,
    // only needs turning back on: there is nothing to download for it.
    QList<ModManifest::Mod> wanted = plan.add;
    QStringList reenable;
    for (int i = 0; i < plan.update.size(); i++)
    {
        if (plan.update[i].source == "manual")
            reenable << plan.replaced[i].file;
        else
            wanted << plan.update[i];
    }

    // 1. Ask Modrinth and CurseForge for the exact files.
    QStringList modrinthIds, flameIds;
    for (const auto& mod : wanted)
        (mod.source == "modrinth" ? modrinthIds : flameIds) << mod.version;
    QByteArray modrinthReply, flameReply;
    NetJob::Ptr lookup(new NetJob(tr("Finding mods"), APPLICATION->network()));
    if (!modrinthIds.isEmpty())
    {
        QUrl url("https://api.modrinth.com/v2/versions");
        QUrlQuery query;
        query.addQueryItem("ids", QString::fromUtf8(
                                      QJsonDocument(QJsonArray::fromStringList(modrinthIds))
                                          .toJson(QJsonDocument::Compact)));
        url.setQuery(query);
        lookup->addNetAction(Net::Download::makeByteArray(url, &modrinthReply));
    }
    QString error;
    if (!modrinthIds.isEmpty() && !runTask(lookup.get(), &error))
        return setSyncError(tr("Couldn't reach Modrinth: %1").arg(error));
    if (!flameIds.isEmpty())
    {
        FlameAPI api;
        auto job = api.getFiles(flameIds, &flameReply);
        if (!runTask(job.get(), &error))
            return setSyncError(tr("Couldn't reach CurseForge: %1").arg(error));
    }

    QHash<QString, ModPlatform::IndexedVersion> found;  // version id -> file
    try
    {
        for (const auto& v : QJsonDocument::fromJson(modrinthReply).array())
        {
            auto obj = v.toObject();
            auto file = Modrinth::loadIndexedPackVersion(obj, "sha512");
            found.insert("modrinth:" + file.fileId.toString(), file);
        }
        for (const auto& v : QJsonDocument::fromJson(flameReply).object().value("data").toArray())
        {
            auto obj = v.toObject();
            auto file = FlameMod::loadIndexedPackVersion(obj);
            found.insert("curseforge:" + file.fileId.toString(), file);
        }
    }
    catch (const std::exception& e)
    {
        qWarning() << "Friends: bad mod lookup reply" << e.what();
    }

    QList<ResolvedMod> downloads;
    QStringList unavailable = namesOf(plan.manual);
    for (const auto& mod : wanted)
    {
        auto it = found.constFind(mod.source + ":" + mod.version);
        if (it == found.cend() || it->downloadUrl.isEmpty() || it->fileName.isEmpty() ||
            it->fileName.contains('/') || it->fileName.contains('\\'))
        {
            unavailable << mod.name;
            continue;
        }
        ResolvedMod r;
        r.mod = mod;
        r.version = *it;
        r.pack.addonId = it->addonId;
        r.pack.provider = mod.source == "modrinth" ? ModPlatform::Provider::MODRINTH
                                                   : ModPlatform::Provider::FLAME;
        r.pack.name = mod.name;
        r.pack.slug = slugFor(mod);
        downloads.append(r);
    }

    QString friendName = m_sync.value("friendName").toString();
    if (!mc)
    {
        // 2a. A new instance with the friend's Minecraft, loader and mods.
        auto index = APPLICATION->metadataIndex();
        auto version = index->get("net.minecraft", m_remote->minecraft);
        auto uid = uidOfLoader(m_remote->loader);
        InstanceTask* task;
        QList<VanillaCreationTask::ModFile> files;
        for (const auto& r : downloads)
        {
            VanillaCreationTask::ModFile f{r.version.downloadUrl, r.version.fileName, {}, {}};
            (r.version.hash_type == "sha512" ? f.sha512 : f.sha1) =
                QByteArray::fromHex(r.version.hash.toLatin1());
            files.append(f);
        }
        if (uid.isEmpty())
        {
            auto vanilla = new VanillaCreationTask(version);
            vanilla->setMods(files);
            task = vanilla;
        }
        else
        {
            auto vanilla = new VanillaCreationTask(version, uid,
                                                   index->get(uid, m_remote->loaderVersion));
            vanilla->setMods(files);
            task = vanilla;
        }
        task->setName(tr("%1's %2").arg(friendName, m_remote->instance).left(64));
        task->setIcon("default");
        emit createInstance(task);
    }
    else
    {
        // 2b. Download into the chosen instance. ModDownloadTask writes the
        // metadata and removes the old version of a mod it updates.
        auto modList = mc->loaderModList();
        bool indexed = !APPLICATION->settings()->get("ModMetadataDisabled").toBool();
        shared_qobject_ptr<ConcurrentTask> all(new ConcurrentTask(nullptr, tr("Downloading mods")));
        for (const auto& r : downloads)
            all->addTask(Task::Ptr(new ModDownloadTask(r.pack, r.version, modList, indexed)));
        if (!downloads.isEmpty() && !runTask(all.get(), &error))
            return setSyncError(tr("Some mods failed to download: %1").arg(error));
        // 3. Turn off what the friend doesn't have (never deleted).
        QDir mods(mc->modsRoot());
        for (const auto& file : reenable)
            mods.rename(file + ".disabled", file);
        for (const auto& mod : plan.disable)
            mods.rename(mod.file, mod.file + ".disabled");
        mc->loaderModList()->update();
    }

    m_sync["status"] = "done";
    m_sync["manual"] = unavailable;
    m_sync["message"] =
        unavailable.isEmpty()
            ? tr("Done: you have the same mods as %1.").arg(friendName)
            : tr("Done, except %n mod(s) that can't be downloaded. Ask %1 for those files.", "",
                 unavailable.size())
                  .arg(friendName);
    emit syncChanged();
}

// ---------------------------------------------------------------------------
// Local profile picture

QString FriendsBridge::avatar() const
{
    QFileInfo file(AVATAR_FILE);
    if (!file.exists())
        return {};
    return QUrl::fromLocalFile(file.absoluteFilePath()).toString() + "?v=" +
           QString::number(m_avatarRev);
}

void FriendsBridge::pickAvatar()
{
    QString path = QFileDialog::getOpenFileName(
        m_parent, tr("Choose a profile picture"), QString(),
        tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"));
    if (path.isEmpty())
        return;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull())
    {
        setNotice(tr("That image couldn't be opened."));
        return;
    }
    int side = std::min(image.width(), image.height());
    image = image.copy((image.width() - side) / 2, (image.height() - side) / 2, side, side)
                .scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    FS::ensureFilePathExists(AVATAR_FILE);
    if (!image.save(AVATAR_FILE, "PNG"))
    {
        setNotice(tr("The picture couldn't be saved."));
        return;
    }
    m_avatarRev++;
    emit avatarChanged();
}

void FriendsBridge::clearAvatar()
{
    QFile::remove(AVATAR_FILE);
    m_avatarRev++;
    emit avatarChanged();
}
