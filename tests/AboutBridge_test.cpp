#include <QTest>

#include <BuildConfig.h>
#include <ui/AboutBridge.h>

class AboutBridgeTest : public QObject
{
    Q_OBJECT

private slots:
    void identity_comes_from_the_build()
    {
        AboutBridge about(nullptr);
        QCOMPARE(about.name(), BuildConfig.LAUNCHER_NAME);
        QCOMPARE(about.version(), BuildConfig.printableVersionString());
        QVERIFY(!about.version().isEmpty());
        QVERIFY(about.platform().startsWith("Built for"));
    }

    void optional_build_info_is_empty_when_unknown()
    {
        AboutBridge about(nullptr);
        // Only shown by the page when set, so it must never be a placeholder.
        QVERIFY(!about.commit().contains("%1"));
        QVERIFY(!about.buildDate().contains("%1"));
        QVERIFY(!about.channel().contains("%1"));
        QVERIFY(about.copyright().contains("©"));
    }

    void license_is_siftiums_and_credits_wallpapers()
    {
        auto html = AboutBridge::licenseHtml();
        QVERIFY(html.contains("GNU General Public License"));
        QVERIFY(html.contains("Siftium"));
        QVERIFY(html.contains("Pexels"));
        QVERIFY(!html.contains("PolyMC"));
    }
};

QTEST_MAIN(AboutBridgeTest)

#include "AboutBridge_test.moc"
