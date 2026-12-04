#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

#include <quazip/quazip.h>
#include <quazip/quazipfile.h>

#include <servers/PlayitManager.h>
#include <servers/ServerManager.h>

// A jar holding one file, e.g. a mod's metadata.
static void writeJar(const QString& path, const QString& name, const QByteArray& data)
{
    QuaZip zip(path);
    QVERIFY(zip.open(QuaZip::mdCreate));
    QuaZipFile file(&zip);
    QVERIFY(file.open(QIODevice::WriteOnly, QuaZipNewInfo(name)));
    file.write(data);
    file.close();
    zip.close();
}

// A jar with a fabric.mod.json, like a Fabric mod.
static void writeModJar(const QString& path, const QByteArray& modJson)
{
    writeJar(path, "fabric.mod.json", modJson);
}

static void touch(const QString& path)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
}

class ServerManagerTest : public QObject
{
    Q_OBJECT

private slots:
    void test_isValidName()
    {
        QVERIFY(ServerManager::isValidName("My Server"));
        QVERIFY(ServerManager::isValidName("a"));
        QVERIFY(ServerManager::isValidName("survival-1.21_v2"));
        QVERIFY(!ServerManager::isValidName(""));
        QVERIFY(!ServerManager::isValidName(".."));
        QVERIFY(!ServerManager::isValidName("../evil"));
        QVERIFY(!ServerManager::isValidName("a/b"));
        QVERIFY(!ServerManager::isValidName("trailing."));
        QVERIFY(!ServerManager::isValidName(" padded"));
        QVERIFY(!ServerManager::isValidName(QString(41, 'a')));
    }

    void test_parseServerDownload()
    {
        auto parsed = parseServerDownload(
            "{\"downloads\":{\"server\":{\"url\":\"https://x/server.jar\","
            "\"sha1\":\"abc123\"}},"
            "\"javaVersion\":{\"majorVersion\":21}}");
        QCOMPARE(parsed.jarUrl, QString("https://x/server.jar"));
        QCOMPARE(parsed.sha1, QString("abc123"));
        QCOMPARE(parsed.javaMajor, 21);

        auto noServer = parseServerDownload("{\"downloads\":{}}");
        QVERIFY(noServer.jarUrl.isEmpty());
        QCOMPARE(noServer.javaMajor, 8);
    }

    // A failed create must never delete a folder that was already there.
    void test_createKeepsExistingFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto world = dir.filePath("world.dat");
        QFile file(world);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        CreateServerTask task(dir.path(), "1.0", "https://invalid.invalid/");
        task.start();
        QVERIFY(!task.wasSuccessful());
        QVERIFY(QFile::exists(world));
    }

    void test_playerDelta()
    {
        QCOMPARE(ServerManager::playerDelta(
                     "[02:02:41] [Server thread/INFO]: arshia joined the game"),
                 1);
        QCOMPARE(ServerManager::playerDelta(
                     "[02:03:49] [Server thread/INFO]: Sam_2 left the game\r"),
                 -1);
        // Chat quoting the phrase is not a join.
        QCOMPARE(ServerManager::playerDelta(
                     "[02:04:00] [Server thread/INFO]: <sam> joined the game"),
                 0);
        QCOMPARE(ServerManager::playerDelta(
                     "[02:04:00] [Server thread/INFO]: Done (0.192s)!"),
                 0);
    }

    void test_isReadyLine()
    {
        QVERIFY(ServerManager::isReadyLine(
            R"([02:02:41] [Server thread/INFO]: Done (3.214s)! For help, type "help")"));
        QVERIFY(ServerManager::isReadyLine(
            R"([12:00:00] [Server thread/INFO]: Done (12,5s)! For help, type "help")"));
        // Starting up and chat are not "ready".
        QVERIFY(!ServerManager::isReadyLine(
            "[02:02:41] [Server thread/INFO]: Preparing spawn area: 80%"));
        QVERIFY(!ServerManager::isReadyLine(
            "[02:02:41] [Server thread/INFO]: <sam> Done (1s)! For help"));
        QVERIFY(!ServerManager::isReadyLine(""));
    }

    void test_parseProperties()
    {
        auto parsed = parseProperties(
            "#Minecraft server properties\n"
            "motd=A Minecraft Server\n"
            "resource-pack=https\\://example.com/pack.zip\n"
            "level-seed=\n"
            "server-port=25570\r\n");
        QCOMPARE(parsed.size(), 4);
        QCOMPARE(parsed[0].first, QString("motd"));
        QCOMPARE(parsed[0].second, QString("A Minecraft Server"));
        QCOMPARE(parsed[1].second, QString("https://example.com/pack.zip"));
        QCOMPARE(parsed[2].second, QString());
        QCOMPARE(parsed[3].second, QString("25570"));
    }

    void test_updateProperties()
    {
        auto text = QString(
            "#comment\n"
            "motd=Old\n"
            "pvp=true\n");
        auto updated = updateProperties(
            text, {{"motd", "My: Server"}, {"pvp", "true"}, {"new-key", "1"}});
        QCOMPARE(updated, QString("#comment\n"
                                  "motd=My\\: Server\n"
                                  "pvp=true\n"
                                  "new-key=1\n"));
        // What we write reads back as what the user typed.
        QCOMPARE(parseProperties(updated)[0].second, QString("My: Server"));
    }

    void test_parseSecret()
    {
        QCOMPARE(PlayitManager::parseSecret("abc123\n"), QString("abc123"));
        QCOMPARE(PlayitManager::parseSecret("secret_key = \"abc123\"\n"),
                 QString("abc123"));
        QVERIFY(PlayitManager::parseSecret("").isEmpty());
        QVERIFY(PlayitManager::parseSecret("other = \"x\"\n").isEmpty());
    }

    void test_tunnelAddress()
    {
        auto list = QJsonDocument::fromJson(
                        "{\"status\":\"success\",\"data\":{\"tunnels\":["
                        "{\"id\":\"a\",\"tunnel_type\":\"minecraft-java\","
                        "\"port_type\":\"tcp\",\"alloc\":{\"status\":\"allocated\","
                        "\"data\":{\"assigned_domain\":\"fun.joinmc.link\"}},"
                        "\"origin\":{\"data\":{\"local_port\":25565}}},"
                        "{\"id\":\"b\",\"tunnel_type\":\"minecraft-java\","
                        "\"port_type\":\"tcp\",\"alloc\":{\"status\":\"pending\"},"
                        "\"origin\":{\"data\":{\"local_port\":25570}}},"
                        "{\"id\":\"c\",\"tunnel_type\":\"minecraft-java\","
                        "\"port_type\":\"tcp\",\"alloc\":{\"status\":\"allocated\","
                        "\"data\":{\"assigned_domain\":\"cached.joinmc.link\"}},"
                        "\"origin\":{\"data\":{}}}"
                        "]}}")
                        .object();
        QCOMPARE(PlayitManager::tunnelAddress(list, 25565),
                 QString("fun.joinmc.link"));
        // Pending: exists, but has no address yet.
        QVERIFY(PlayitManager::tunnelAddress(list, 25570).isEmpty());
        QVERIFY(PlayitManager::hasTunnel(list, 25570));
        QVERIFY(!PlayitManager::hasTunnel(list, 25580));
        // Several Java tunnels: one without a local port matches nothing.
        QVERIFY(PlayitManager::tunnelAddress(list, 25580).isEmpty());

        // The agent's only Java tunnel is used even without a local port.
        auto single = QJsonDocument::fromJson(
                          "{\"data\":{\"tunnels\":[{\"id\":\"c\","
                          "\"tunnel_type\":\"minecraft-java\",\"alloc\":{"
                          "\"status\":\"allocated\",\"data\":{"
                          "\"assigned_domain\":\"only.joinmc.link\"}},"
                          "\"origin\":{\"data\":{}}}]}}")
                          .object();
        QCOMPARE(PlayitManager::tunnelAddress(single, 25565),
                 QString("only.joinmc.link"));
    }

    void test_serverModFiles()
    {
        QTemporaryDir dir;
        auto mods = dir.path();
        writeModJar(mods + "/sift.jar", R"({"id":"the_sift","version":"1.1.2","environment":"*"})");
        writeModJar(mods + "/noenv.jar", R"({"id":"culling","version":"1.0"})");
        writeModJar(mods + "/sodium.jar", R"({"id":"sodium","version":"0.9","environment":"client"})");
        writeModJar(mods + "/server.jar", R"({"id":"srv","version":"1","environment":"server"})");
        // Two copies of one mod: only the newest goes to the server.
        writeModJar(mods + "/api-old.jar", R"({"id":"fabric-api","version":"0.158.0+26.2"})");
        writeModJar(mods + "/api-new.jar", R"({"id":"fabric-api","version":"0.161.0+26.2"})");
        writeModJar(mods + "/off.jar.disabled", R"({"id":"off","version":"1"})");
        QFile rar(mods + "/mods.rar");
        QVERIFY(rar.open(QIODevice::WriteOnly));
        rar.write("not a jar");
        rar.close();

        auto files = serverModFiles(mods);
        files.sort();
        QCOMPARE(files, QStringList({"api-new.jar", "noenv.jar", "server.jar", "sift.jar"}));
    }

    void test_serverModFilesQuilt()
    {
        QTemporaryDir dir;
        auto mods = dir.path();
        writeJar(mods + "/q.jar", "quilt.mod.json",
                 R"({"quilt_loader":{"id":"qmod","version":"2.0"}})");
        writeJar(mods + "/qclient.jar", "quilt.mod.json",
                 R"({"quilt_loader":{"id":"qc","version":"1"},"minecraft":{"environment":"client"}})");
        writeModJar(mods + "/f.jar", R"({"id":"fmod","version":"1"})");
        writeModJar(mods + "/fclient.jar", R"({"id":"fc","version":"1","environment":"client"})");

        auto files = serverModFiles(mods, "quilt");
        files.sort();
        QCOMPARE(files, QStringList({"f.jar", "q.jar"}));
    }

    void test_serverModFilesForge()
    {
        QTemporaryDir dir;
        auto mods = dir.path();
        writeJar(mods + "/jei-old.jar", "META-INF/mods.toml",
                 "modLoader=\"javafml\"\nloaderVersion=\"[47,)\"\n[[mods]]\nmodId=\"jei\"\nversion=\"15.2.0\"\n");
        writeJar(mods + "/jei-new.jar", "META-INF/mods.toml",
                 "[[mods]]\n  modId = \"jei\"\n  version = \"15.10.1\"\n");
        writeJar(mods + "/neo.jar", "META-INF/neoforge.mods.toml",
                 "[[mods]]\nmodId=\"neomod\"\nversion=\"1.0\"\n");
        writeJar(mods + "/old.jar", "mcmod.info", R"([{"modid":"oldmod","version":"1.0"}])");
        writeModJar(mods + "/fabriconly.jar", R"({"id":"fab","version":"1"})");

        auto files = serverModFiles(mods, "forge");
        files.sort();
        QCOMPARE(files, QStringList({"jei-new.jar", "neo.jar", "old.jar"}));
        QCOMPARE(serverModFiles(mods, "neoforge").size(), 3);
    }

    void test_parseLatestInstaller()
    {
        auto fabric = R"([{"version":"1.2.0-beta","stable":false},
                          {"version":"1.1.0","stable":true},
                          {"version":"1.0.3","stable":true}])";
        QCOMPARE(parseLatestInstaller(fabric), QString("1.1.0"));
        // Quilt's list has no stable flag; the first entry is the newest.
        auto quilt = R"([{"version":"0.15.1","url":"x"},{"version":"0.15.0"}])";
        QCOMPARE(parseLatestInstaller(quilt), QString("0.15.1"));
        QCOMPARE(parseLatestInstaller("[]"), QString());
        QCOMPARE(parseLatestInstaller("not json"), QString());
    }

    void test_launchArgs()
    {
        QTemporaryDir dir;
        auto d = dir.path();
        QJsonObject vanilla{{"version", "26.2"}};
        QCOMPARE(launchArgs(d, vanilla), QStringList());  // no jar yet
        touch(d + "/server.jar");
        QCOMPARE(launchArgs(d, vanilla), QStringList({"-jar", "server.jar"}));

        touch(d + "/fabric-server-launch.jar");
        QCOMPARE(launchArgs(d, {{"loader", "fabric"}}),
                 QStringList({"-jar", "fabric-server-launch.jar"}));
        touch(d + "/quilt-server-launch.jar");
        QCOMPARE(launchArgs(d, {{"loader", "quilt"}}),
                 QStringList({"-jar", "quilt-server-launch.jar"}));

        // Old Forge: a runnable jar next to the server; the installer is skipped.
        touch(d + "/forge-1.16.5-36.2.34-installer.jar");
        QCOMPARE(launchArgs(d, {{"loader", "forge"}}), QStringList());
        touch(d + "/forge-1.16.5-36.2.34.jar");
        QCOMPARE(launchArgs(d, {{"loader", "forge"}}),
                 QStringList({"-jar", "forge-1.16.5-36.2.34.jar"}));

        // Modern Forge / NeoForge: a Java argument file in libraries.
#ifdef Q_OS_WIN
        QString args = "win_args.txt";
#else
        QString args = "unix_args.txt";
#endif
        touch(d + "/libraries/net/neoforged/neoforge/21.1.77/" + args);
        QCOMPARE(launchArgs(d, {{"loader", "neoforge"}}),
                 QStringList({"@libraries/net/neoforged/neoforge/21.1.77/" + args}));
    }

    void test_resources()
    {
        // Unset: lite, the old fixed 2 GB heap.
        auto r = resourcesFromMetadata(QJsonObject{});
        QCOMPARE(r.preset, QString("lite"));
        QCOMPARE(resourceArgs(r), (QStringList{"-Xmx2G", "-XX:ActiveProcessorCount=2"}));

        auto json = QJsonDocument::fromJson("{\"resources\": {\"ramGb\": 8, \"cpus\": 6, \"storageGb\": 50}}");
        QCOMPARE(resourcesFromMetadata(json.object()).preset, QString("high"));

        // Edited values no longer match a preset; nonsense is clamped.
        auto custom = normalizeResources({"ultra", 0, 3, 100000});
        QCOMPARE(custom.preset, QString("custom"));
        QCOMPARE(custom.ramGb, 1);
        QCOMPARE(custom.storageGb, 16384);

        QStringList names;
        for (auto& p : resourcePresets())
            names << p.preset;
        QCOMPARE(names, (QStringList{"lite", "standard", "high", "ultra"}));
    }
};

QTEST_GUILESS_MAIN(ServerManagerTest)

#include "ServerManager_test.moc"
