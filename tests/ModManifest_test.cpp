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

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

#include <friends/ModManifest.h>

using ModManifest::Mod;

static Mod mod(QString source, QString project, QString version,
               QString file = {}, QString sha1 = {}, bool enabled = true)
{
    Mod m;
    m.name = file.isEmpty() ? project : file;
    m.file = file.isEmpty() ? project + ".jar" : file;
    m.source = source;
    m.project = project;
    m.version = version;
    m.sha1 = sha1;
    m.enabled = enabled;
    return m;
}

static void write(const QString& path, const QByteArray& data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

class ModManifestTest : public QObject
{
    Q_OBJECT

private slots:
    void jsonRoundTrip()
    {
        ModManifest::Manifest m;
        m.instance = "Survival";
        m.minecraft = "1.21.4";
        m.loader = "fabric";
        m.loaderVersion = "0.16.9";
        m.mods = {mod("modrinth", "AANobbMI", "abc123"),
                  mod("curseforge", "238222", "5001", "jei.jar"),
                  mod("manual", "", "", "custom.jar", QString(40, 'a'), false)};
        auto back = ModManifest::fromJson(ModManifest::toJson(m));
        QVERIFY(back);
        QCOMPARE(back->minecraft, QString("1.21.4"));
        QCOMPARE(back->mods.size(), 3);
        QCOMPARE(back->mods[1].version, QString("5001"));
        QCOMPARE(back->mods[2].enabled, false);
        QCOMPARE(back->mods[2].sha1, QString(40, 'a'));
    }

    void rejectsBadLists()
    {
        ModManifest::Manifest m;
        m.minecraft = "1.21.4";
        m.mods = {mod("modrinth", "AANobbMI", "abc123")};
        auto json = ModManifest::toJson(m);
        QVERIFY(ModManifest::fromJson(json));

        auto bad = json;
        bad["format"] = 2;
        QVERIFY(!ModManifest::fromJson(bad));

        bad = json;
        bad["loader"] = "rift";
        QVERIFY(!ModManifest::fromJson(bad));

        // File names that would escape the mods folder.
        for (QString file : {"../evil.jar", "a/b.jar", "C:\\x.jar", ".hidden.jar"})
        {
            bad = json;
            auto mods = bad["mods"].toArray();
            auto first = mods[0].toObject();
            first["file"] = file;
            mods[0] = first;
            bad["mods"] = mods;
            QVERIFY2(!ModManifest::fromJson(bad), qPrintable(file));
        }

        bad = json;
        auto mods = bad["mods"].toArray();
        auto first = mods[0].toObject();
        first["source"] = "curseforge";
        first["project"] = "not-a-number";
        mods[0] = first;
        bad["mods"] = mods;
        QVERIFY(!ModManifest::fromJson(bad));
    }

    void compareFindsEveryChange()
    {
        QList<Mod> local{mod("modrinth", "sodium", "v1"),
                         mod("modrinth", "lithium", "v1"),
                         mod("modrinth", "extra", "v1"),
                         mod("curseforge", "100", "7", "", {}, false),
                         mod("manual", "", "", "same.jar", QString(40, 'b'))};
        QList<Mod> remote{mod("modrinth", "sodium", "v1"),
                          mod("modrinth", "lithium", "v2"),
                          mod("modrinth", "iris", "v1"),
                          mod("curseforge", "100", "7"),
                          mod("manual", "", "", "same.jar", QString(40, 'b')),
                          mod("manual", "", "", "their.jar", QString(40, 'c')),
                          mod("modrinth", "off", "v1", "off.jar", {}, false)};
        auto plan = ModManifest::compare(local, remote);
        QCOMPARE(plan.same, 2);  // sodium, same.jar
        QCOMPARE(plan.add.size(), 1);
        QCOMPARE(plan.add[0].project, QString("iris"));
        QCOMPARE(plan.update.size(), 2);  // lithium v2, and the disabled CurseForge mod
        QCOMPARE(plan.replaced[0].version, QString("v1"));
        QCOMPARE(plan.disable.size(), 1);
        QCOMPARE(plan.disable[0].project, QString("extra"));
        QCOMPARE(plan.manual.size(), 1);
        QCOMPARE(plan.manual[0].file, QString("their.jar"));
    }

    void manualMatchesDownloadedCopyByHash()
    {
        QList<Mod> local{mod("modrinth", "sodium", "v1", "sodium.jar", QString(40, 'd'))};
        QList<Mod> remote{mod("manual", "", "", "sodium-renamed.jar", QString(40, 'd'))};
        auto plan = ModManifest::compare(local, remote);
        QCOMPARE(plan.same, 1);
        QVERIFY(plan.isEmpty());
    }

    void scansModsFolder()
    {
        QTemporaryDir dir;
        QDir mods(dir.path());
        QVERIFY(mods.mkpath(".index"));
        write(mods.filePath("borderless-mining-1.1.1+1.18.jar"), "jar one");
        write(mods.filePath("handmade.jar.disabled"), "jar two");
        write(mods.filePath("notes.txt"), "not a mod");
        QVERIFY(QFile::copy(QFINDTESTDATA("testdata/Packwiz/borderless-mining.pw.toml"),
                            mods.filePath(".index/borderless-mining.pw.toml")));

        auto list = ModManifest::scanModsFolder(dir.path());
        QCOMPARE(list.size(), 2);
        const Mod* indexed = list[0].source == "modrinth" ? &list[0] : &list[1];
        const Mod* manual = list[0].source == "modrinth" ? &list[1] : &list[0];
        QCOMPARE(indexed->name, QString("Borderless Mining"));
        QCOMPARE(indexed->project, QString("kYq5qkSL"));
        QCOMPARE(indexed->version, QString("ug2qKTPR"));
        QCOMPARE(indexed->enabled, true);
        QCOMPARE(indexed->sha1.size(), 40);
        QCOMPARE(manual->source, QString("manual"));
        QCOMPARE(manual->file, QString("handmade.jar"));
        QCOMPARE(manual->enabled, false);

        auto missing = ModManifest::filesWithoutMetadata(dir.path());
        QCOMPARE(missing.size(), 1);
        QVERIFY(missing[0].endsWith("handmade.jar.disabled"));
    }
};

QTEST_GUILESS_MAIN(ModManifestTest)

#include "ModManifest_test.moc"
