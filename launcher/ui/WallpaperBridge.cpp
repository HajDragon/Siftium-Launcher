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

#include "WallpaperBridge.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <algorithm>

static const qint64 MaxImageBytes = 30LL * 1024 * 1024;

WallpaperBridge::WallpaperBridge(SettingsObjectPtr settings,
                                 const QString& dataRoot, QObject* parent)
    : QObject(parent), m_settings(settings), m_dir(dataRoot + "/wallpapers")
{
    m_settings->registerSetting("GlassWallpaper", QString("sky"));
    m_settings->registerSetting("GlassWallpaperDim", 0.25);
    m_settings->registerSetting("GlassWallpaperBlur", 0.0);

    QFile file(":/wallpapers/wallpapers.json");
    if (file.open(QIODevice::ReadOnly))
        for (auto entry : QJsonDocument::fromJson(file.readAll()).array())
        {
            auto o = entry.toObject();
            auto id = o["id"].toString();
            if (id.isEmpty())
                continue;
            QVariantMap r;
            r["id"] = id;
            r["name"] = o["name"].toString();
            r["author"] = o["author"].toString();
            r["thumb"] = "qrc:/wallpapers/" + id + "-thumb.webp";
            r["source"] = "qrc:/wallpapers/" + id + ".webp";
            m_bundled.append(r);
        }
}

QString WallpaperBridge::customPath() const
{
    auto files = QDir(m_dir).entryList({"custom.*"}, QDir::Files);
    return files.isEmpty() ? QString() : m_dir + "/" + files.first();
}

QVariantMap WallpaperBridge::row(const QString& id) const
{
    if (id == "custom")
    {
        auto url = QUrl::fromLocalFile(customPath()).toString();
        return {{"id", "custom"}, {"name", tr("Your image")}, {"author", ""},
                {"thumb", url}, {"source", url}};
    }
    for (auto& v : m_bundled)
        if (v.toMap()["id"] == id)
            return v.toMap();
    return {};
}

QVariantList WallpaperBridge::list() const
{
    QVariantList out;
    out.append(QVariantMap{{"id", "sky"},
                           {"name", tr("Siftium night sky")},
                           {"author", ""},
                           {"thumb", ""},
                           {"source", ""}});
    out.append(m_bundled);
    if (!customPath().isEmpty())
        out.append(row("custom"));
    return out;
}

QString WallpaperBridge::current() const
{
    auto id = m_settings->get("GlassWallpaper").toString();
    if (id == "custom")
        return customPath().isEmpty() ? "sky" : id;
    return row(id).isEmpty() ? "sky" : id;
}

QString WallpaperBridge::source() const
{
    return row(current()).value("source").toString();
}

double WallpaperBridge::dim() const
{
    return std::clamp(m_settings->get("GlassWallpaperDim").toDouble(), 0.0,
                      0.8);
}

double WallpaperBridge::blur() const
{
    return std::clamp(m_settings->get("GlassWallpaperBlur").toDouble(), 0.0,
                      1.0);
}

void WallpaperBridge::setCurrent(const QString& id)
{
    if (id != "sky" && row(id).isEmpty())
        return setCurrent("sky");
    m_settings->set("GlassWallpaper", id);
    emit changed();
}

void WallpaperBridge::setDim(double value)
{
    m_settings->set("GlassWallpaperDim", std::clamp(value, 0.0, 0.8));
    emit changed();
}

void WallpaperBridge::setBlur(double value)
{
    m_settings->set("GlassWallpaperBlur", std::clamp(value, 0.0, 1.0));
    emit changed();
}

void WallpaperBridge::pickCustom()
{
    auto path = QFileDialog::getOpenFileName(
        nullptr, tr("Choose a wallpaper"), QString(),
        tr("Images (*.jpg *.jpeg *.png *.webp)"));
    if (!path.isEmpty())
        importFile(path);
}

void WallpaperBridge::removeCustom()
{
    bool wasCurrent = m_settings->get("GlassWallpaper").toString() == "custom";
    for (auto& old : QDir(m_dir).entryList({"custom.*"}, QDir::Files))
        QFile::remove(m_dir + "/" + old);
    m_lastError.clear();
    if (wasCurrent)
        m_settings->set("GlassWallpaper", "sky");
    emit changed();
}

bool WallpaperBridge::importFile(const QString& path, QString* error)
{
    auto fail = [&](const QString& message) {
        m_lastError = message;
        if (error)
            *error = message;
        emit changed();
        return false;
    };
    QFileInfo info(path);
    if (!info.isFile())
        return fail(tr("That file could not be found."));
    if (info.size() > MaxImageBytes)
        return fail(tr("That image is larger than 30 MB."));
    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    auto format = QString::fromLatin1(reader.format()).toLower();
    if (format == "jpeg")
        format = "jpg";
    if (!QStringList({"jpg", "png", "webp"}).contains(format) ||
        reader.read().isNull())
        return fail(tr("That is not a JPG, PNG or WebP image."));

    QDir().mkpath(m_dir);
    for (auto& old : QDir(m_dir).entryList({"custom.*"}, QDir::Files))
        QFile::remove(m_dir + "/" + old);
    if (!QFile::copy(path, m_dir + "/custom." + format))
        return fail(tr("The image could not be copied."));
    m_lastError.clear();
    setCurrent("custom");
    return true;
}
