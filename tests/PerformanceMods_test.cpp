#include <QTest>

#include <modplatform/modrinth/PerformanceMods.h>

class PerformanceModsTest : public QObject
{
    Q_OBJECT

    static QByteArray version(const char* number, const char* type, const char* game,
                              const char* loader, const char* file, const char* hash)
    {
        QString json = "{\"version_number\":\"%1\",\"version_type\":\"%2\",\"game_versions\":[\"%3\"],"
                       "\"loaders\":[\"%4\"],\"files\":[{\"primary\":true,\"url\":\"https://cdn/%5\","
                       "\"filename\":\"%5\",\"hashes\":{\"sha512\":\"%6\"}}]}";
        return json.arg(number, type, game, loader, file, hash).toUtf8();
    }

private slots:
    void catalog_has_the_core_mods_for_each_loader()
    {
        auto fabric = PerformanceMods::catalog("fabric");
        auto forge = PerformanceMods::catalog("forge");
        QStringList fabricSlugs, forgeSlugs;
        for (auto& m : fabric)
            fabricSlugs << m.slug;
        for (auto& m : forge)
            forgeSlugs << m.slug;
        QVERIFY(fabricSlugs.contains("sodium"));
        QVERIFY(fabricSlugs.contains("lithium"));
        QVERIFY(forgeSlugs.contains("embeddium"));
        QVERIFY(!forgeSlugs.contains("sodium"));
        QVERIFY(PerformanceMods::catalog("quilt").isEmpty());
        QVERIFY(!fabric.first().available);
    }

    void fabric_list_has_no_modernfix_and_neoforge_has_sodium()
    {
        for (auto& m : PerformanceMods::catalog("fabric"))
            QVERIFY(m.slug != "modernfix");
        bool sodium = false;
        for (auto& m : PerformanceMods::catalog("neoforge"))
            sodium = sodium || m.slug == "sodium";
        QVERIFY(sodium);
    }

    void edited_removes_and_adds_without_duplicates()
    {
        PerformanceMod extra;
        extra.slug = "spark";
        extra.name = "spark";
        PerformanceMod dup;
        dup.slug = "lithium";
        auto list = PerformanceMods::edited("fabric", {extra, dup}, {"sodium"});
        QStringList slugs;
        for (auto& m : list)
            slugs << m.slug;
        QVERIFY(!slugs.contains("sodium"));
        QCOMPARE(slugs.count("lithium"), 1);
        QCOMPARE(slugs.last(), QString("spark"));
    }

    void parseSearch_reads_hits_and_ignores_junk()
    {
        auto hits = PerformanceMods::parseSearch(
            "{\"hits\":[{\"slug\":\"spark\",\"title\":\"spark\",\"description\":\"profiler\"},{\"slug\":\"\"}]}");
        QCOMPARE(hits.size(), 1);
        QCOMPARE(hits[0].about, QString("profiler"));
        QVERIFY(PerformanceMods::parseSearch("nope").isEmpty());
    }

    void resolve_prefers_release_over_beta()
    {
        QByteArray reply = "[" + version("2.0-beta", "beta", "1.21", "fabric", "b.jar", "ab") + ","
                           + version("1.9", "release", "1.21", "fabric", "r.jar", "cd") + "]";
        PerformanceMod mod;
        QVERIFY(PerformanceMods::resolve(reply, "1.21", "fabric", mod));
        QCOMPARE(mod.filename, QString("r.jar"));
        QCOMPARE(mod.versionName, QString("1.9"));
        QCOMPARE(mod.sha512, QByteArray::fromHex("cd"));
        QVERIFY(mod.available);
    }

    void resolve_falls_back_to_beta()
    {
        QByteArray reply = "[" + version("2.0-beta", "beta", "1.21", "fabric", "b.jar", "ab") + "]";
        PerformanceMod mod;
        QVERIFY(PerformanceMods::resolve(reply, "1.21", "fabric", mod));
        QCOMPARE(mod.filename, QString("b.jar"));
    }

    void resolve_rejects_other_versions_and_loaders()
    {
        QByteArray reply = "[" + version("1.0", "release", "1.20", "fabric", "a.jar", "ab") + ","
                           + version("1.0", "release", "1.21", "forge", "f.jar", "ab") + "]";
        PerformanceMod mod;
        QVERIFY(!PerformanceMods::resolve(reply, "1.21", "fabric", mod));
        QVERIFY(!mod.available);
    }

    void resolve_rejects_bad_replies()
    {
        PerformanceMod mod;
        QVERIFY(!PerformanceMods::resolve("", "1.21", "fabric", mod));
        QVERIFY(!PerformanceMods::resolve("[]", "1.21", "fabric", mod));
        QVERIFY(!PerformanceMods::resolve("{\"error\":1}", "1.21", "fabric", mod));
        // A file without a hash cannot be verified, so it is not offered.
        QByteArray noHash = "[" + version("1.0", "release", "1.21", "fabric", "a.jar", "") + "]";
        QVERIFY(!PerformanceMods::resolve(noHash, "1.21", "fabric", mod));
    }
};

QTEST_GUILESS_MAIN(PerformanceModsTest)

#include "PerformanceMods_test.moc"
