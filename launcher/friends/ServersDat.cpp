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

#include "ServersDat.h"

#include <FileSystem.h>
#include <io/stream_reader.h>
#include <io/stream_writer.h>
#include <tag_compound.h>
#include <tag_list.h>
#include <tag_string.h>
#include <value.h>

#include <QFileInfo>
#include <sstream>

namespace
{

QString serversDatPath(const QString& gameRoot)
{
    return FS::PathCombine(gameRoot, "servers.dat");
}

/** Null when the file can't be parsed. */
std::unique_ptr<nbt::tag_compound> loadServersDat(const QString& file)
{
    try
    {
        QByteArray input = FS::read(file);
        std::istringstream in(std::string(input.constData(), input.size()));
        auto pair = nbt::io::read_compound(in);
        if (pair.first != "" || !pair.second)
            return nullptr;
        return std::move(pair.second);
    }
    catch (...)
    {
        return nullptr;
    }
}

QString stringField(nbt::tag_compound& c, const char* key)
{
    if (!c.has_key(key, nbt::tag_type::String))
        return {};
    std::string s(c[key]);
    return QString::fromStdString(s);
}

}  // namespace

namespace ServersDat
{

QList<QPair<QString, QString>> read(const QString& gameRoot)
{
    QList<QPair<QString, QString>> out;
    auto root = loadServersDat(serversDatPath(gameRoot));
    if (!root || !root->has_key("servers", nbt::tag_type::List))
        return out;
    auto& list = root->at("servers").as<nbt::tag_list>();
    if (list.el_type() != nbt::tag_type::Compound)
        return out;
    for (auto& v : list)
    {
        auto& c = v.as<nbt::tag_compound>();
        out.append({stringField(c, "name"), stringField(c, "ip")});
    }
    return out;
}

bool addServer(const QString& gameRoot, const QString& name,
               const QString& address)
{
    const QString file = serversDatPath(gameRoot);
    std::unique_ptr<nbt::tag_compound> root;
    if (QFileInfo::exists(file))
    {
        root = loadServersDat(file);
        if (!root)
            return false;  // don't overwrite a list we can't read
    }
    else
    {
        root = std::make_unique<nbt::tag_compound>();
    }

    nbt::tag_list servers(nbt::tag_type::Compound);
    if (root->has_key("servers", nbt::tag_type::List))
    {
        auto& old = root->at("servers").as<nbt::tag_list>();
        if (old.el_type() == nbt::tag_type::Compound)
        {
            for (auto& v : old)
            {
                auto& c = v.as<nbt::tag_compound>();
                if (stringField(c, "ip").trimmed().compare(
                        address.trimmed(), Qt::CaseInsensitive) == 0)
                    return true;  // already there
            }
        }
    }

    nbt::tag_compound entry;
    entry.insert("name", name.trimmed().toStdString());
    entry.insert("ip", address.trimmed().toStdString());
    servers.push_back(std::move(entry));
    if (root->has_key("servers", nbt::tag_type::List))
    {
        auto& old = root->at("servers").as<nbt::tag_list>();
        if (old.el_type() == nbt::tag_type::Compound)
            for (auto& v : old)
                servers.push_back(v.as<nbt::tag_compound>().clone());
    }
    root->put("servers", nbt::value(std::move(servers)));

    try
    {
        if (!FS::ensureFilePathExists(file))
            return false;
        std::ostringstream s;
        nbt::io::write_tag("", *root, s);
        FS::write(file, QByteArray(s.str().data(), (int)s.str().size()));
        return true;
    }
    catch (...)
    {
        return false;
    }
}

}  // namespace ServersDat
