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

#include <QSignalSpy>
#include <QTest>

#include <friends/FriendsClient.h>
#include <minecraft/auth/AccountData.h>
#include <ui/FriendsBridge.h>

static const QString BOB = "0123456789abcdef0123456789abcdef";

class FriendsClientTest : public QObject
{
    Q_OBJECT

private slots:
    void accountWithoutProfileShowsItsOwnName()
    {
        AccountData data;
        data.type = AccountType::MSA;
        data.xboxApiToken.extra["gtg"] = "Gamertag";
        QCOMPARE(data.profileName(), QString("Gamertag"));
        data.minecraftProfile.name = "Player";
        QCOMPARE(data.profileName(), QString("Player"));
    }

    void tracksFriendsAndPresence()
    {
        FriendsClient client(nullptr);
        QSignalSpy changed(&client, &FriendsClient::friendsChanged);
        client.handleMessage(R"({"t":"hello","uuid":"ffffffffffffffffffffffffffffffff","name":"Alice"})");
        QCOMPARE(client.myName(), QString("Alice"));
        client.handleMessage(QString(R"({"t":"friends","friends":[{"uuid":"%1","name":"Bob","state":"friend","online":false}]})").arg(BOB));
        QCOMPARE(client.friends().size(), 1);
        QVERIFY(!client.isFriendOnline(BOB));
        client.handleMessage(QString(R"({"t":"presence","uuid":"%1","online":true})").arg(BOB));
        QVERIFY(client.isFriendOnline(BOB));
        QCOMPARE(client.nameOf(BOB), QString("Bob"));
        QCOMPARE(changed.count(), 2);
        client.handleMessage("pong");
        client.handleMessage("garbage");
        QCOMPARE(changed.count(), 2);
    }

    void forwardsRelayedMessages()
    {
        FriendsClient client(nullptr);
        QSignalSpy invites(&client, &FriendsClient::inviteReceived);
        QSignalSpy requests(&client, &FriendsClient::modSyncRequested);
        QSignalSpy replies(&client, &FriendsClient::modSyncReplied);
        QSignalSpy errors(&client, &FriendsClient::serviceError);
        client.handleMessage(QString(R"({"t":"invite","id":"i1","from":"%1","fromName":"Bob","address":"play.example.net","port":25565,"serverName":"S","mcVersion":"1.21.4","loader":"fabric","expires":1})").arg(BOB));
        client.handleMessage(QString(R"({"t":"modsync.request","from":"%1","fromName":"Bob","reqId":"r1"})").arg(BOB));
        client.handleMessage(QString(R"({"t":"modsync.reply","from":"%1","fromName":"Bob","reqId":"r1","manifest":{"format":1}})").arg(BOB));
        client.handleMessage(R"({"t":"error","code":"offline","message":"Your friend is offline.","ref":"r1"})");
        QCOMPARE(invites.count(), 1);
        QCOMPARE(invites[0][0].toMap()["address"].toString(), QString("play.example.net"));
        QCOMPARE(requests.count(), 1);
        QCOMPARE(replies.count(), 1);
        QCOMPARE(replies[0][3].toJsonObject()["format"].toInt(), 1);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors[0][2].toString(), QString("r1"));
    }

    void splitsAddresses()
    {
        using P = QPair<QString, int>;
        QCOMPARE(FriendsBridge::splitAddress("play.example.net"), P("play.example.net", 25565));
        QCOMPARE(FriendsBridge::splitAddress(" mc.example.net:25570 "), P("mc.example.net", 25570));
        QCOMPARE(FriendsBridge::splitAddress("192.168.1.4:1"), P("192.168.1.4", 1));
        QCOMPARE(FriendsBridge::splitAddress("[2001:db8::1]:25566"), P("[2001:db8::1]", 25566));
        QCOMPARE(FriendsBridge::splitAddress("bad host").second, 0);
        QCOMPARE(FriendsBridge::splitAddress("x.net:70000").second, 0);
        QCOMPARE(FriendsBridge::splitAddress("http://x.net").second, 0);
        QCOMPARE(FriendsBridge::splitAddress("").second, 0);
    }
};

QTEST_GUILESS_MAIN(FriendsClientTest)

#include "FriendsClient_test.moc"
