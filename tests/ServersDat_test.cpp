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
#include <QTemporaryDir>
#include <QTest>

#include <friends/ServersDat.h>

class ServersDatTest : public QObject
{
    Q_OBJECT

private slots:
    void createsListWhenMissing()
    {
        QTemporaryDir dir;
        QVERIFY(ServersDat::addServer(dir.path(), "Friend's world", "play.example.net"));
        auto list = ServersDat::read(dir.path());
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].first, QString("Friend's world"));
        QCOMPARE(list[0].second, QString("play.example.net"));
    }

    void addsOnTopAndKeepsOthers()
    {
        QTemporaryDir dir;
        QVERIFY(ServersDat::addServer(dir.path(), "Old", "old.example.net"));
        QVERIFY(ServersDat::addServer(dir.path(), "New", "new.example.net:25570"));
        auto list = ServersDat::read(dir.path());
        QCOMPARE(list.size(), 2);
        QCOMPARE(list[0].second, QString("new.example.net:25570"));
        QCOMPARE(list[1].first, QString("Old"));
    }

    void skipsDuplicates()
    {
        QTemporaryDir dir;
        QVERIFY(ServersDat::addServer(dir.path(), "A", "same.example.net"));
        QVERIFY(ServersDat::addServer(dir.path(), "B", "SAME.example.net"));
        QCOMPARE(ServersDat::read(dir.path()).size(), 1);
    }

    void leavesUnreadableFileAlone()
    {
        QTemporaryDir dir;
        QFile f(QDir(dir.path()).filePath("servers.dat"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("definitely not NBT");
        f.close();
        QVERIFY(!ServersDat::addServer(dir.path(), "X", "x.example.net"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("definitely not NBT"));
    }
};

QTEST_GUILESS_MAIN(ServersDatTest)

#include "ServersDat_test.moc"
