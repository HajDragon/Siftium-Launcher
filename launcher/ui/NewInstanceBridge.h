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

#pragma once

#include <QObject>
#include <QQuickImageProvider>
#include <QPointer>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class InstanceTask;
class PerformanceMods;
struct PerformanceMod;
class NewInstanceDialog;
class QAbstractItemModel;
class QAbstractItemView;
class QPixmap;
class QSize;
class QWidget;

/**
 * Bridge between the glass New instance page (ui/glass/NewInstanceView.qml)
 * and the classic NewInstanceDialog, which stays alive but hidden and does
 * all the work (its pages, tasks and checks). Exposed to QML as `newInstance`.
 */
class NewInstanceBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isOpen READ isOpen NOTIFY changed)
    Q_PROPERTY(QVariantList sources READ sources NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(QString placeholder READ placeholder NOTIFY changed)
    Q_PROPERTY(QString group READ group NOTIFY changed)
    Q_PROPERTY(QStringList groups READ groups NOTIFY changed)
    Q_PROPERTY(QString iconKey READ iconKey NOTIFY changed)
    Q_PROPERTY(bool canCreate READ canCreate NOTIFY changed)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList loaderRows READ loaderRows NOTIFY rowsChanged)
    Q_PROPERTY(int loaderRow READ loaderRow NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap toggles READ toggles NOTIFY changed)
    Q_PROPERTY(QString importText READ importText NOTIFY changed)
    Q_PROPERTY(QString kind READ kind NOTIFY changed)
    Q_PROPERTY(QVariantList packs READ packs NOTIFY packsChanged)
    Q_PROPERTY(int packRow READ packRow NOTIFY packsChanged)
    Q_PROPERTY(QStringList sortOptions READ sortOptions NOTIFY packsChanged)
    Q_PROPERTY(int sortIndex READ sortIndex NOTIFY packsChanged)
    Q_PROPERTY(QStringList versionOptions READ versionOptions NOTIFY packsChanged)
    Q_PROPERTY(int versionIndex READ versionIndex NOTIFY packsChanged)
    Q_PROPERTY(QString description READ description NOTIFY packsChanged)
    Q_PROPERTY(int logoRev READ logoRev NOTIFY logosChanged)
    Q_PROPERTY(QString perfLoader READ perfLoader NOTIFY perfChanged)
    Q_PROPERTY(QVariantList perfMods READ perfMods NOTIFY perfChanged)
    Q_PROPERTY(bool perfLoading READ perfLoading NOTIFY perfChanged)
    Q_PROPERTY(QString perfError READ perfError NOTIFY perfChanged)
    Q_PROPERTY(QVariantList perfHits READ perfHits NOTIFY perfChanged)
    Q_PROPERTY(bool perfSearching READ perfSearching NOTIFY perfChanged)

public:
    explicit NewInstanceBridge(QWidget* host);
    ~NewInstanceBridge() override;

    bool isOpen() const { return !m_dialog.isNull(); }
    QVariantList sources() const;
    QString source() const { return m_source; }
    QString placeholder() const;
    QString group() const;
    QStringList groups() const;
    QString iconKey() const;
    bool canCreate() const;
    QVariantList rows() const;
    int currentRow() const;
    QVariantList loaderRows() const;
    int loaderRow() const;
    /** Filter and loader switches of the Vanilla page, by widget name. */
    QVariantMap toggles() const;
    QString importText() const;
    /** vanilla | import | optimized | pack */
    QString kind() const;
    /** The modpack list of a platform page: name, summary and logo state. */
    QVariantList packs() const;
    int packRow() const;
    QStringList sortOptions() const;
    int sortIndex() const;
    QStringList versionOptions() const;
    int versionIndex() const;
    QString description() const;
    int logoRev() const { return m_logoRev; }
    /** The Optimized source: loader ("fabric"|"forge") and its mod checklist. */
    QString perfLoader() const { return m_perfLoader; }
    QVariantList perfMods() const;
    bool perfLoading() const;
    QString perfError() const;
    QVariantList perfHits() const;
    bool perfSearching() const;
    /** The logo of one pack as shown in the list (empty when not loaded). */
    QPixmap logo(int row, const QSize& size) const;

    /** Name (DisplayRole or the title role) and summary of each pack. */
    static QVariantList packRowsOf(QAbstractItemModel* model);

    /** One map per row: `cols` is the display text of every column. */
    static QVariantList rowsOf(QAbstractItemModel* model);
    static int currentRowOf(const QAbstractItemView* view);
    static void selectRow(QAbstractItemView* view, int row);

    /** Names of the switches the Vanilla page has (see toggles()). */
    static QStringList toggleNames();

    Q_INVOKABLE void open(const QString& group, const QString& url);
    Q_INVOKABLE void close();
    Q_INVOKABLE void selectSource(const QString& id);
    Q_INVOKABLE void setName(const QString& name);
    Q_INVOKABLE void setGroup(const QString& group);
    Q_INVOKABLE void pickIcon();
    Q_INVOKABLE void selectRow(int row);
    Q_INVOKABLE void selectLoaderRow(int row);
    Q_INVOKABLE void setToggle(const QString& name, bool on);
    Q_INVOKABLE void refreshVersions();
    Q_INVOKABLE void search(const QString& text);
    Q_INVOKABLE void setImportText(const QString& text);
    Q_INVOKABLE void browseImport();
    Q_INVOKABLE void setPerfLoader(const QString& loader);
    Q_INVOKABLE void setPerfMod(const QString& slug, bool on);
    /** Search Modrinth for a mod to add to the Optimized list. */
    Q_INVOKABLE void searchPerfMods(const QString& text);
    Q_INVOKABLE void addPerfMod(const QString& slug, const QString& name, const QString& about);
    /** Takes a mod out of the list (built-in or added). */
    Q_INVOKABLE void removePerfMod(const QString& slug);
    /** Back to the built-in list. */
    Q_INVOKABLE void resetPerfMods();
    Q_INVOKABLE void selectPack(int row);
    Q_INVOKABLE void searchPacks(const QString& text);
    Q_INVOKABLE void setSort(int index);
    Q_INVOKABLE void setVersion(int index);
    /** Creates the instance (same task the classic dialog would return). */
    Q_INVOKABLE void create();
    /** Opens the classic dialog for the sources not yet in glass. */
    Q_INVOKABLE void openClassic();

signals:
    void changed();
    void rowsChanged();
    void selectionChanged();
    void packsChanged();
    void logosChanged();
    void perfChanged();
    /** The task to run and the group it goes in. Ownership passes on. */
    void created(InstanceTask* task, const QString& group);
    void closed();
    void classicRequested(const QString& group, const QString& url);

private:
    template <class T>
    T* page() const;
    QAbstractItemView* versionView(const QString& widgetName) const;
    QWidget* pageWidget() const;
    template <class T>
    T* packWidget(const char* name) const;
    void watchPackModel();
    void watchViews();
    void refreshPerf();
    void reloadPerf();
    QList<PerformanceMod> perfAdded() const;
    QStringList perfRemoved() const;
    QString selectedMinecraft() const;

    QWidget* m_host;
    QPointer<NewInstanceDialog> m_dialog;
    QString m_source = "vanilla";
    QString m_openUrl;
    int m_logoRev = 0;
    QPointer<QAbstractItemModel> m_watched;
    PerformanceMods* m_perf = nullptr;
    QString m_perfLoader = "fabric";
    QString m_perfShown;    // "<version>|<loader>" the list was loaded for
    QStringList m_perfOff;  // slugs the user unticked
};

/** "image://packlogo/<row>/<rev>" from the current platform page. */
class PackLogoProvider : public QQuickImageProvider
{
public:
    explicit PackLogoProvider(NewInstanceBridge* bridge)
        : QQuickImageProvider(QQuickImageProvider::Pixmap), m_bridge(bridge)
    {
    }
    QPixmap requestPixmap(const QString& id, QSize* size,
                          const QSize& requestedSize) override;

private:
    NewInstanceBridge* m_bridge;
};
