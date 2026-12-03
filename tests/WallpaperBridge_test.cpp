#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

#include <settings/INISettingsObject.h>
#include <ui/WallpaperBridge.h>

class WallpaperBridgeTest : public QObject
{
    Q_OBJECT

    QTemporaryDir dir;

    SettingsObjectPtr makeSettings()
    {
        return std::make_shared<INISettingsObject>(dir.filePath("test.cfg"));
    }

    QString makeImage(const QString& name, const char* format = nullptr)
    {
        QImage image(64, 40, QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        QString path = dir.filePath(name);
        [&] { QVERIFY(image.save(path, format)); }();
        return path;
    }

private slots:
    void initTestCase() { QVERIFY(dir.isValid()); }

    void defaults_to_sky()
    {
        WallpaperBridge bridge(makeSettings(), dir.filePath("d1"), nullptr);
        QCOMPARE(bridge.current(), QString("sky"));
        QVERIFY(bridge.source().isEmpty());
        QCOMPARE(bridge.dim(), 0.25);
        QCOMPARE(bridge.blur(), 0.0);
        QCOMPARE(bridge.list().first().toMap()["id"].toString(), QString("sky"));
    }

    void dim_and_blur_are_clamped()
    {
        WallpaperBridge bridge(makeSettings(), dir.filePath("d2"), nullptr);
        bridge.setDim(2);
        QCOMPARE(bridge.dim(), 0.8);
        bridge.setDim(-1);
        QCOMPARE(bridge.dim(), 0.0);
        bridge.setBlur(5);
        QCOMPARE(bridge.blur(), 1.0);
    }

    void unknown_id_falls_back_to_sky()
    {
        WallpaperBridge bridge(makeSettings(), dir.filePath("d3"), nullptr);
        bridge.setCurrent("no-such-wallpaper");
        QCOMPARE(bridge.current(), QString("sky"));
    }

    void choice_persists_across_instances()
    {
        auto root = dir.filePath("d4");
        {
            WallpaperBridge bridge(makeSettings(), root, nullptr);
            bridge.setDim(0.5);
            bridge.setBlur(0.4);
        }
        WallpaperBridge again(makeSettings(), root, nullptr);
        QCOMPARE(again.dim(), 0.5);
        QCOMPARE(again.blur(), 0.4);
    }

    void importFile_copies_valid_image()
    {
        auto root = dir.filePath("d5");
        WallpaperBridge bridge(makeSettings(), root, nullptr);
        QString error;
        QVERIFY(bridge.importFile(makeImage("a.png"), &error));
        QVERIFY(QFile::exists(root + "/wallpapers/custom.png"));
        QCOMPARE(bridge.current(), QString("custom"));
        QVERIFY(bridge.source().startsWith("file:///"));
        QCOMPARE(bridge.list().last().toMap()["id"].toString(), QString("custom"));
    }

    void importFile_rejects_non_image()
    {
        WallpaperBridge bridge(makeSettings(), dir.filePath("d6"), nullptr);
        QString path = dir.filePath("fake.jpg");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("this is not an image");
        f.close();
        QString error;
        QVERIFY(!bridge.importFile(path, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(bridge.lastError(), error);
        QCOMPARE(bridge.current(), QString("sky"));
    }

    void importFile_rejects_over_30MB()
    {
        WallpaperBridge bridge(makeSettings(), dir.filePath("d7"), nullptr);
        QString path = dir.filePath("big.png");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.resize(31LL * 1024 * 1024);
        f.close();
        QString error;
        QVERIFY(!bridge.importFile(path, &error));
        QVERIFY(!error.isEmpty());
    }

    void importing_again_replaces_old_custom()
    {
        auto root = dir.filePath("d8");
        WallpaperBridge bridge(makeSettings(), root, nullptr);
        QVERIFY(bridge.importFile(makeImage("b.png")));
        QVERIFY(bridge.importFile(makeImage("c.jpg", "JPG")));
        QCOMPARE(QDir(root + "/wallpapers").entryList(QDir::Files).size(), 1);
        QVERIFY(QFile::exists(root + "/wallpapers/custom.jpg"));
    }

    void removeCustom_deletes_file_and_returns_to_sky()
    {
        auto root = dir.filePath("d10");
        WallpaperBridge bridge(makeSettings(), root, nullptr);
        QVERIFY(bridge.importFile(makeImage("e.png")));
        bridge.removeCustom();
        QVERIFY(!QFile::exists(root + "/wallpapers/custom.png"));
        QCOMPARE(bridge.current(), QString("sky"));
        QVERIFY(bridge.list().last().toMap()["id"].toString() != "custom");
    }

    void removeCustom_keeps_a_bundled_choice()
    {
        auto root = dir.filePath("d11");
        WallpaperBridge bridge(makeSettings(), root, nullptr);
        QVERIFY(bridge.importFile(makeImage("f.png")));
        bridge.setCurrent("sky");
        bridge.removeCustom();
        QCOMPARE(bridge.current(), QString("sky"));
        QVERIFY(QDir(root + "/wallpapers").entryList({"custom.*"}, QDir::Files).isEmpty());
    }

    void missing_custom_falls_back_to_sky()
    {
        auto root = dir.filePath("d9");
        {
            WallpaperBridge bridge(makeSettings(), root, nullptr);
            QVERIFY(bridge.importFile(makeImage("d.png")));
        }
        QFile::remove(root + "/wallpapers/custom.png");
        WallpaperBridge again(makeSettings(), root, nullptr);
        QCOMPARE(again.current(), QString("sky"));
        QVERIFY(again.source().isEmpty());
    }
};

QTEST_MAIN(WallpaperBridgeTest)

#include "WallpaperBridge_test.moc"
