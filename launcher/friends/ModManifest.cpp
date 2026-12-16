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

#include "ModManifest.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

#include "modplatform/packwiz/Packwiz.h"

namespace ModManifest
{

namespace
{

const QString DISABLED = ".disabled";

bool shortText(const QString& s, int max = 128)
{
    if (s.size() > max)
        return false;
    for (QChar c : s)
        if (c.unicode() < 0x20 || c.unicode() == 0x7f)
            return false;
    return true;
}

bool safeFileName(const QString& s)
{
    // A plain file name: it ends up in a path on the friend's computer.
    static const QRegularExpression ok("^[^/\\\\:*?\"<>|]{1,128}$");
    return ok.match(s).hasMatch() && s != "." && s != ".." &&
           !s.startsWith('.') && shortText(s);
}

bool idText(const QString& s)
{
    static const QRegularExpression ok("^[A-Za-z0-9_-]{1,64}$");
    return ok.match(s).hasMatch();
}

QString sha1Of(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(&f);
    return QString::fromLatin1(h.result().toHex());
}

/** File name -> full path, for jars and zips in the folder (enabled or not). */
QHash<QString, QString> modFiles(const QString& modsDir)
{
    QHash<QString, QString> out;
    QDir dir(modsDir);
    for (const auto& name : dir.entryList(
             {"*.jar", "*.zip", "*.jar.disabled", "*.zip.disabled"},
             QDir::Files))
        out.insert(name, dir.filePath(name));
    return out;
}

}  // namespace

QString Mod::key() const
{
    if (source == "manual")
        return "manual:" + (sha1.isEmpty() ? file.toLower() : sha1);
    return source + ":" + project;
}

QJsonObject toJson(const Manifest& m)
{
    QJsonArray mods;
    for (const auto& mod : m.mods)
    {
        QJsonObject o{{"name", mod.name},
                      {"file", mod.file},
                      {"enabled", mod.enabled},
                      {"source", mod.source}};
        if (mod.source != "manual")
        {
            o["project"] = mod.project;
            o["version"] = mod.version;
        }
        if (!mod.sha1.isEmpty())
            o["sha1"] = mod.sha1;
        mods.append(o);
    }
    return {{"format", FORMAT},
            {"instance", m.instance},
            {"minecraft", m.minecraft},
            {"loader", m.loader},
            {"loaderVersion", m.loaderVersion},
            {"mods", mods}};
}

std::optional<Manifest> fromJson(const QJsonObject& json)
{
    if (json.value("format").toInt() != FORMAT)
        return std::nullopt;
    Manifest m;
    m.instance = json.value("instance").toString();
    m.minecraft = json.value("minecraft").toString();
    m.loader = json.value("loader").toString();
    m.loaderVersion = json.value("loaderVersion").toString();
    static const QRegularExpression version("^[A-Za-z0-9._+ -]{0,64}$");
    static const QStringList loaders{"", "fabric", "quilt", "forge",
                                     "neoforge"};
    if (!shortText(m.instance, 64) || !version.match(m.minecraft).hasMatch() ||
        m.minecraft.isEmpty() || !loaders.contains(m.loader) ||
        !version.match(m.loaderVersion).hasMatch())
        return std::nullopt;

    auto mods = json.value("mods").toArray();
    if (mods.size() > MAX_MODS)
        return std::nullopt;
    static const QRegularExpression sha1("^[0-9a-f]{40}$");
    for (const auto& v : mods)
    {
        auto o = v.toObject();
        Mod mod;
        mod.name = o.value("name").toString();
        mod.file = o.value("file").toString();
        mod.enabled = o.value("enabled").toBool(true);
        mod.source = o.value("source").toString();
        mod.sha1 = o.value("sha1").toString();
        if (!shortText(mod.name) || !safeFileName(mod.file) ||
            (!mod.sha1.isEmpty() && !sha1.match(mod.sha1).hasMatch()))
            return std::nullopt;
        if (mod.source == "modrinth" || mod.source == "curseforge")
        {
            mod.project = o.value("project").toVariant().toString();
            mod.version = o.value("version").toVariant().toString();
            if (!idText(mod.project) || !idText(mod.version))
                return std::nullopt;
            if (mod.source == "curseforge" &&
                (mod.project.toLongLong() <= 0 || mod.version.toLongLong() <= 0))
                return std::nullopt;
        }
        else if (mod.source != "manual")
        {
            return std::nullopt;
        }
        if (mod.name.isEmpty())
            mod.name = mod.file;
        m.mods.append(mod);
    }
    return m;
}

QList<Mod> scanModsFolder(const QString& modsDir)
{
    QList<Mod> out;
    auto files = modFiles(modsDir);
    QSet<QString> covered;

    QDir indexDir(QDir(modsDir).filePath(".index"));
    for (const auto& entry : indexDir.entryList({"*.pw.toml"}, QDir::Files))
    {
        QString slug = entry.chopped(QString(".pw.toml").size());
        auto meta = Packwiz::V1::getIndexForMod(indexDir, slug);
        if (!meta.isValid() || meta.filename.isEmpty())
            continue;
        QString path;
        bool enabled = true;
        if (files.contains(meta.filename))
            path = files.value(meta.filename);
        else if (files.contains(meta.filename + DISABLED))
        {
            path = files.value(meta.filename + DISABLED);
            enabled = false;
        }
        else
            continue;  // metadata for a file that is gone
        covered.insert(QFileInfo(path).fileName());

        Mod mod;
        mod.name = meta.name.isEmpty() ? meta.filename : meta.name;
        mod.file = meta.filename;
        mod.enabled = enabled;
        mod.slug = slug;
        mod.sha1 = sha1Of(path);
        bool official = meta.api_url.isEmpty();
        if (meta.provider == ModPlatform::Provider::MODRINTH && official)
            mod.source = "modrinth";
        else if (meta.provider == ModPlatform::Provider::FLAME)
            mod.source = "curseforge";
        else
            mod.source = "manual";  // other Modrinth-compatible sources
        if (mod.source != "manual")
        {
            mod.project = meta.project_id.toString();
            mod.version = meta.file_id.toString();
        }
        out.append(mod);
    }

    for (auto it = files.cbegin(); it != files.cend(); ++it)
    {
        if (covered.contains(it.key()))
            continue;
        Mod mod;
        mod.enabled = !it.key().endsWith(DISABLED);
        mod.file = mod.enabled ? it.key() : it.key().chopped(DISABLED.size());
        mod.name = mod.file;
        mod.source = "manual";
        mod.sha1 = sha1Of(it.value());
        out.append(mod);
    }
    std::sort(out.begin(), out.end(), [](const Mod& a, const Mod& b)
              { return a.name.compare(b.name, Qt::CaseInsensitive) < 0; });
    return out;
}

QStringList filesWithoutMetadata(const QString& modsDir)
{
    QStringList out;
    for (const auto& mod : scanModsFolder(modsDir))
        if (mod.source == "manual" && mod.slug.isEmpty())
            out.append(QDir(modsDir).filePath(
                mod.enabled ? mod.file : mod.file + DISABLED));
    return out;
}

Plan compare(const QList<Mod>& local, const QList<Mod>& remote)
{
    Plan plan;
    QHash<QString, Mod> mine;
    for (const auto& mod : local)
        mine.insert(mod.key(), mod);
    // Manual mods can also match a downloaded copy of the same file.
    QHash<QString, QString> bySha1;
    for (const auto& mod : local)
        if (!mod.sha1.isEmpty())
            bySha1.insert(mod.sha1, mod.key());

    QSet<QString> wanted;
    for (const auto& theirs : remote)
    {
        if (!theirs.enabled)
            continue;
        QString key = theirs.key();
        if (!mine.contains(key) && !theirs.sha1.isEmpty() &&
            bySha1.contains(theirs.sha1))
            key = bySha1.value(theirs.sha1);
        wanted.insert(key);
        auto it = mine.constFind(key);
        if (it == mine.cend())
        {
            (theirs.source == "manual" ? plan.manual : plan.add).append(theirs);
            continue;
        }
        bool sameVersion =
            (!theirs.sha1.isEmpty() && theirs.sha1 == it->sha1) ||
            (theirs.source != "manual" && theirs.version == it->version);
        if (sameVersion && it->enabled)
            plan.same++;
        else if (theirs.source == "manual" && !sameVersion)
            plan.manual.append(theirs);
        else
        {
            // A different version, or ours is disabled: take theirs.
            plan.update.append(theirs);
            plan.replaced.append(*it);
        }
    }
    for (const auto& mod : local)
        if (mod.enabled && !wanted.contains(mod.key()))
            plan.disable.append(mod);
    return plan;
}

}  // namespace ModManifest
