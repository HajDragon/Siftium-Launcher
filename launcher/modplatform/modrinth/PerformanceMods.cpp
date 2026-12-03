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

#include "PerformanceMods.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>

#include "Application.h"
#include "net/Download.h"

QList<PerformanceMod> PerformanceMods::catalog(const QString& loader)
{
    auto mod = [](const char* slug, const char* name, const char* about) {
        PerformanceMod m;
        m.slug = slug;
        m.name = name;
        m.about = about;
        return m;
    };
    QList<PerformanceMod> out;
    if (loader == "fabric")
    {
        out << mod("fabric-api", "Fabric API", "Library most Fabric mods need")
            << mod("sodium", "Sodium", "Much faster rendering engine")
            << mod("sodium-extra", "Sodium Extra", "More video options for Sodium")
            << mod("lithium", "Lithium", "Faster game logic: AI, collisions, ticking")
            << mod("ferrite-core", "FerriteCore", "Uses less memory")
            << mod("immediatelyfast", "ImmediatelyFast", "Faster HUD, text and item drawing")
            << mod("entityculling", "Entity Culling", "Skips entities you cannot see")
            << mod("c2me-fabric", "C2ME", "Parallel chunk loading and generation")
            << mod("noisium", "Noisium", "Faster terrain generation")
            << mod("scalablelux", "ScalableLux", "Faster lighting")
            << mod("krypton", "Krypton", "Faster networking")
            << mod("dynamic-fps", "Dynamic FPS", "Saves power when the window is in the background");
    }
    else if (loader == "forge")
    {
        out << mod("embeddium", "Embeddium", "Much faster rendering engine (Sodium for Forge)")
            << mod("canary", "Canary", "Faster game logic (Lithium for Forge)")
            << mod("ferrite-core", "FerriteCore", "Uses less memory")
            << mod("modernfix", "ModernFix", "Faster startup, less memory, bug fixes")
            << mod("immediatelyfast", "ImmediatelyFast", "Faster HUD, text and item drawing")
            << mod("entityculling", "Entity Culling", "Skips entities you cannot see")
            << mod("noisium", "Noisium", "Faster terrain generation")
            << mod("dynamic-fps", "Dynamic FPS", "Saves power when the window is in the background")
            << mod("ksyxis", "Ksyxis", "Faster world loading")
            << mod("fps-reducer", "FPS Reducer", "Lowers the frame rate while the window is in the background");
    }
    else if (loader == "neoforge")
    {
        // NeoForge is where most of these mods live for the newest Minecraft versions.
        out << mod("sodium", "Sodium", "Much faster rendering engine")
            << mod("sodium-extra", "Sodium Extra", "More video options for Sodium")
            << mod("lithium", "Lithium", "Faster game logic: AI, collisions, ticking")
            << mod("ferrite-core", "FerriteCore", "Uses less memory")
            << mod("modernfix", "ModernFix", "Faster startup, less memory, bug fixes")
            << mod("immediatelyfast", "ImmediatelyFast", "Faster HUD, text and item drawing")
            << mod("entityculling", "Entity Culling", "Skips entities you cannot see")
            << mod("c2me-neoforge", "C2ME", "Parallel chunk loading and generation")
            << mod("noisium", "Noisium", "Faster terrain generation")
            << mod("scalablelux", "ScalableLux", "Faster lighting")
            << mod("dynamic-fps", "Dynamic FPS", "Saves power when the window is in the background")
            << mod("ksyxis", "Ksyxis", "Faster world loading");
    }
    return out;
}

QList<PerformanceMod> PerformanceMods::edited(const QString& loader, const QList<PerformanceMod>& added,
                                              const QStringList& removed)
{
    QList<PerformanceMod> out;
    QStringList seen;
    for (auto mod : catalog(loader))
        if (!removed.contains(mod.slug))
        {
            seen << mod.slug;
            out << mod;
        }
    for (auto mod : added)
        if (!seen.contains(mod.slug))
        {
            seen << mod.slug;
            out << mod;
        }
    return out;
}

QList<PerformanceMod> PerformanceMods::parseSearch(const QByteArray& reply)
{
    QList<PerformanceMod> out;
    for (auto entry : QJsonDocument::fromJson(reply).object()["hits"].toArray())
    {
        auto hit = entry.toObject();
        PerformanceMod mod;
        mod.slug = hit["slug"].toString();
        mod.name = hit["title"].toString();
        mod.about = hit["description"].toString();
        if (!mod.slug.isEmpty() && !mod.name.isEmpty())
            out << mod;
    }
    return out;
}

bool PerformanceMods::resolve(const QByteArray& reply, const QString& mcVersion,
                              const QString& loader, PerformanceMod& mod)
{
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(reply, &error);
    if (error.error != QJsonParseError::NoError || !doc.isArray())
        return false;

    // Release beats beta beats alpha; inside a kind the API lists newest first.
    const QStringList kinds{"release", "beta", "alpha"};
    QJsonObject best;
    int bestRank = kinds.size();
    for (auto entry : doc.array())
    {
        auto version = entry.toObject();
        auto games = version["game_versions"].toArray();
        auto loaders = version["loaders"].toArray();
        if (!games.contains(mcVersion) || !loaders.contains(loader))
            continue;
        int rank = kinds.indexOf(version["version_type"].toString());
        if (rank >= 0 && rank < bestRank)
        {
            best = version;
            bestRank = rank;
        }
    }
    if (bestRank == kinds.size())
        return false;

    QJsonObject file;
    for (auto entry : best["files"].toArray())
    {
        auto candidate = entry.toObject();
        if (file.isEmpty() || candidate["primary"].toBool())
            file = candidate;
    }
    auto hash = QByteArray::fromHex(
        file["hashes"].toObject()["sha512"].toString().toLatin1());
    if (file["url"].toString().isEmpty() || file["filename"].toString().isEmpty() || hash.isEmpty())
        return false;

    mod.versionName = best["version_number"].toString();
    mod.url = file["url"].toString();
    mod.filename = file["filename"].toString();
    mod.sha512 = hash;
    mod.available = true;
    return true;
}

void PerformanceMods::load(const QString& mcVersion, const QString& loader,
                           const QList<PerformanceMod>& added, const QStringList& removed)
{
    int generation = ++m_generation;
    m_mods = edited(loader, added, removed);
    m_error.clear();
    if (m_job)
        m_job->abort();
    m_job.reset();
    if (mcVersion.isEmpty() || m_mods.isEmpty())
    {
        m_loading = false;
        emit changed();
        return;
    }
    m_loading = true;
    emit changed();

    auto replies = std::make_shared<std::vector<QByteArray>>(m_mods.size());
    NetJob::Ptr job{new NetJob(tr("Optimisation mods"), APPLICATION->network())};
    for (int i = 0; i < m_mods.size(); i++)
    {
        QUrl url("https://api.modrinth.com/v2/project/" + m_mods[i].slug + "/version");
        QUrlQuery query;
        query.addQueryItem("game_versions", "[\"" + mcVersion + "\"]");
        query.addQueryItem("loaders", "[\"" + loader + "\"]");
        url.setQuery(query);
        job->addNetAction(Net::Download::makeByteArray(url, &(*replies)[i]));
    }
    m_job = job;
    connect(job.get(), &NetJob::finished, this, [this, generation, replies, mcVersion, loader]() {
        if (generation != m_generation)
            return;  // the user changed version or loader meanwhile
        bool any = false;
        for (int i = 0; i < m_mods.size(); i++)
            any = resolve((*replies)[i], mcVersion, loader, m_mods[i]) || any;
        if (!any && m_job && !m_job->wasSuccessful())
            m_error = tr("Could not reach Modrinth.");
        m_loading = false;
        emit changed();
    });
    job->start();
}

void PerformanceMods::search(const QString& text)
{
    int generation = ++m_searchGeneration;
    if (m_searchJob)
        m_searchJob->abort();
    m_searchJob.reset();
    m_hits.clear();
    if (text.trimmed().isEmpty())
    {
        m_searching = false;
        emit searched();
        return;
    }
    m_searching = true;
    emit searched();

    auto reply = std::make_shared<QByteArray>();
    QUrl url("https://api.modrinth.com/v2/search");
    QUrlQuery query;
    query.addQueryItem("query", text.trimmed());
    query.addQueryItem("facets", "[[\"project_type:mod\"]]");
    query.addQueryItem("limit", "6");
    url.setQuery(query);
    NetJob::Ptr job{new NetJob(tr("Search mods"), APPLICATION->network())};
    job->addNetAction(Net::Download::makeByteArray(url, reply.get()));
    m_searchJob = job;
    connect(job.get(), &NetJob::finished, this, [this, generation, reply]() {
        if (generation != m_searchGeneration)
            return;
        m_hits = parseSearch(*reply);
        m_searching = false;
        emit searched();
    });
    job->start();
}

#include "moc_PerformanceMods.cpp"
