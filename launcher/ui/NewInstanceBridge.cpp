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

#include "NewInstanceBridge.h"

#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QComboBox>
#include <QIcon>
#include <QPixmap>
#include <QPushButton>
#include <QTextBrowser>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QTimer>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "Application.h"
#include "InstanceTask.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "modplatform/modrinth/PerformanceMods.h"
#include "ui/dialogs/IconPickerDialog.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include "ui/pages/BasePage.h"
#include "ui/pages/modplatform/ImportPage.h"
#include "ui/pages/modplatform/VanillaPage.h"
#include "ui/widgets/PageContainer.h"
#include "ui/widgets/VersionSelectWidget.h"

NewInstanceBridge::NewInstanceBridge(QWidget* host)
    : QObject(host), m_host(host)
{
    m_perf = new PerformanceMods(this);
    APPLICATION->settings()->registerSetting("OptimizedModsAdded", QString("[]"));
    APPLICATION->settings()->registerSetting("OptimizedModsRemoved", QString("[]"));
    connect(m_perf, &PerformanceMods::searched, this, &NewInstanceBridge::perfChanged);
    connect(m_perf, &PerformanceMods::changed, this, &NewInstanceBridge::perfChanged);
    connect(m_perf, &PerformanceMods::changed, this, &NewInstanceBridge::changed);
    // shortcut: the classic pages load their lists on their own schedule, so
    // the bridge looks for changes twice a second instead of hooking every
    // model; replace with model signals if this ever costs anything.
    auto poll = new QTimer(this);
    poll->setInterval(400);
    connect(poll, &QTimer::timeout, this, [this]() {
        if (!m_dialog)
            return;
        static thread_local QString lastRows, lastSel;
        auto view = versionView("versionList");
        auto loader = versionView("loaderVersionList");
        QString rowsNow = QString("%1/%2/%3")
                              .arg(view && view->model() ? view->model()->rowCount() : -1)
                              .arg(loader && loader->model() ? loader->model()->rowCount() : -1)
                              .arg(m_source);
        QString selNow = QString("%1/%2").arg(currentRowOf(view)).arg(currentRowOf(loader));
        if (rowsNow != lastRows)
        {
            lastRows = rowsNow;
            emit rowsChanged();
        }
        refreshPerf();
        watchPackModel();
        static thread_local QString lastPacks;
        QString packsNow;
        if (kind() == "pack")
        {
            auto packView = packWidget<QAbstractItemView>("packView");
            auto sort = packWidget<QComboBox>("sortByBox");
            auto versions = packWidget<QComboBox>("versionSelectionBox");
            packsNow = QString("%1/%2/%3/%4/%5/%6/%7")
                           .arg(packView && packView->model() ? packView->model()->rowCount() : -1)
                           .arg(currentRowOf(packView))
                           .arg(sort ? sort->count() : -1)
                           .arg(sort ? sort->currentIndex() : -1)
                           .arg(versions ? versions->count() : -1)
                           .arg(versions ? versions->currentIndex() : -1)
                           .arg(qHash(description()));
        }
        packsNow += m_source;
        if (packsNow != lastPacks)
        {
            lastPacks = packsNow;
            emit packsChanged();
        }
        if (selNow != lastSel)
        {
            lastSel = selNow;
            emit selectionChanged();
        }
    });
    poll->start();
}

NewInstanceBridge::~NewInstanceBridge()
{
    delete m_dialog;
}

template <class T>
T* NewInstanceBridge::page() const
{
    return m_dialog ? m_dialog->findChild<T*>() : nullptr;
}

QAbstractItemView* NewInstanceBridge::versionView(const QString& widgetName) const
{
    auto vanilla = page<VanillaPage>();
    if (!vanilla)
        return nullptr;
    auto widget = vanilla->findChild<VersionSelectWidget*>(widgetName);
    return widget ? widget->findChild<QAbstractItemView*>() : nullptr;
}

QVariantList NewInstanceBridge::rowsOf(QAbstractItemModel* model)
{
    QVariantList out;
    if (!model)
        return out;
    for (int r = 0; r < model->rowCount(); r++)
    {
        QStringList cols;
        for (int c = 0; c < model->columnCount(); c++)
            cols.append(model->data(model->index(r, c), Qt::DisplayRole).toString());
        out.append(QVariantMap{{"cols", cols},
                               {"name", cols.value(0)}});
    }
    return out;
}

int NewInstanceBridge::currentRowOf(const QAbstractItemView* view)
{
    if (!view || !view->currentIndex().isValid() || view->currentIndex().parent().isValid())
        return -1;
    return view->currentIndex().row();
}

void NewInstanceBridge::selectRow(QAbstractItemView* view, int row)
{
    if (!view || !view->model() || row < 0 || row >= view->model()->rowCount())
        return;
    auto index = view->model()->index(row, 0);
    view->setCurrentIndex(index);
    if (view->selectionModel())
        view->selectionModel()->select(
            index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
}

QStringList NewInstanceBridge::toggleNames()
{
    return {"releaseFilter", "snapshotFilter", "oldSnapshotFilter",
            "betaFilter",    "alphaFilter",    "experimentsFilter",
            "noneFilter",    "forgeFilter",    "neoForgeFilter",
            "fabricFilter",  "quiltFilter",    "liteLoaderFilter"};
}

QVariantList NewInstanceBridge::sources() const
{
    QVariantList out;
    if (!m_dialog)
        return out;
    out.append(QVariantMap{{"id", "optimized"}, {"name", tr("Optimized")}});
    for (auto page : m_dialog->pages())
    {
        // shortcut: the legacy FTB page has three lists and its own tabs;
        // it is not in glass yet (see the design doc).
        if (page->id() == "legacy_ftb" || !page->shouldDisplay())
            continue;
        out.append(QVariantMap{{"id", page->id()}, {"name", page->displayName()}});
    }
    return out;
}

QWidget* NewInstanceBridge::pageWidget() const
{
    if (!m_dialog)
        return nullptr;
    // Optimized uses the Vanilla page for the version and loader choice.
    const QString id = m_source == "optimized" ? QString("vanilla") : m_source;
    for (auto page : m_dialog->pages())
        if (page->id() == id)
            return dynamic_cast<QWidget*>(page);
    return nullptr;
}

template <class T>
T* NewInstanceBridge::packWidget(const char* name) const
{
    auto widget = pageWidget();
    return widget ? widget->findChild<T*>(name) : nullptr;
}

QString NewInstanceBridge::kind() const
{
    if (m_source == "vanilla" || m_source == "import" || m_source == "optimized")
        return m_source;
    return "pack";
}

QVariantList NewInstanceBridge::packRowsOf(QAbstractItemModel* model)
{
    // 257 and 258 are the title and description roles of the Modrinth model.
    QVariantList out;
    if (!model)
        return out;
    for (int r = 0; r < model->rowCount(); r++)
    {
        auto index = model->index(r, 0);
        auto name = model->data(index, Qt::DisplayRole).toString();
        if (name.isEmpty())
            name = model->data(index, 257).toString();
        auto summary = model->data(index, 258).toString();
        if (summary.isEmpty())
            summary = model->data(index, Qt::ToolTipRole).toString();
        out.append(QVariantMap{{"name", name}, {"summary", summary}});
    }
    return out;
}

QVariantList NewInstanceBridge::packs() const
{
    auto view = packWidget<QAbstractItemView>("packView");
    return packRowsOf(view ? view->model() : nullptr);
}

int NewInstanceBridge::packRow() const
{
    return currentRowOf(packWidget<QAbstractItemView>("packView"));
}

QStringList NewInstanceBridge::sortOptions() const
{
    QStringList out;
    if (auto box = packWidget<QComboBox>("sortByBox"))
        for (int i = 0; i < box->count(); i++)
            out.append(box->itemText(i));
    return out;
}

int NewInstanceBridge::sortIndex() const
{
    auto box = packWidget<QComboBox>("sortByBox");
    return box ? box->currentIndex() : -1;
}

QStringList NewInstanceBridge::versionOptions() const
{
    QStringList out;
    if (auto box = packWidget<QComboBox>("versionSelectionBox"))
        for (int i = 0; i < box->count(); i++)
            out.append(box->itemText(i));
    return out;
}

int NewInstanceBridge::versionIndex() const
{
    auto box = packWidget<QComboBox>("versionSelectionBox");
    return box ? box->currentIndex() : -1;
}

QString NewInstanceBridge::description() const
{
    auto browser = packWidget<QTextBrowser>("packDescription");
    return browser ? browser->toHtml() : QString();
}

QPixmap NewInstanceBridge::logo(int row, const QSize& size) const
{
    auto view = packWidget<QAbstractItemView>("packView");
    if (!view || !view->model() || row < 0 || row >= view->model()->rowCount())
        return {};
    auto value = view->model()->data(view->model()->index(row, 0), Qt::DecorationRole);
    if (value.canConvert<QIcon>())
        return value.value<QIcon>().pixmap(size);
    return value.value<QPixmap>();
}

void NewInstanceBridge::watchPackModel()
{
    auto view = kind() == "pack" ? packWidget<QAbstractItemView>("packView") : nullptr;
    auto model = view ? view->model() : nullptr;
    if (model == m_watched)
        return;
    m_watched = model;
    if (!model)
        return;
    auto bump = [this]() {
        m_logoRev++;
        emit logosChanged();
    };
    connect(model, &QAbstractItemModel::dataChanged, this, bump);
    connect(model, &QAbstractItemModel::modelReset, this, bump);
    connect(model, &QAbstractItemModel::rowsInserted, this, bump);
}

QString NewInstanceBridge::placeholder() const
{
    return m_dialog ? m_dialog->placeholderName() : QString();
}

QString NewInstanceBridge::group() const
{
    return m_dialog ? m_dialog->instGroup() : QString();
}

QStringList NewInstanceBridge::groups() const
{
    return m_dialog ? m_dialog->groupNames() : QStringList();
}

QString NewInstanceBridge::iconKey() const
{
    return m_dialog ? m_dialog->iconKey() : QString("default");
}

bool NewInstanceBridge::canCreate() const
{
    if (!m_dialog || !m_dialog->canCreate())
        return false;
    // Optimized needs a loader build, or the mods would have nothing to run on.
    return m_source != "optimized" || (loaderRow() >= 0 && !perfLoading());
}

QString NewInstanceBridge::selectedMinecraft() const
{
    auto vanilla = page<VanillaPage>();
    auto version = vanilla ? vanilla->selectedVersion() : nullptr;
    return version ? version->descriptor() : QString();
}

QVariantList NewInstanceBridge::perfMods() const
{
    QVariantList out;
    for (const auto& mod : m_perf->mods())
        out.append(QVariantMap{{"slug", mod.slug},
                               {"name", mod.name},
                               {"about", mod.about},
                               {"available", mod.available},
                               {"version", mod.versionName},
                               {"checked", mod.available && !m_perfOff.contains(mod.slug)}});
    return out;
}

bool NewInstanceBridge::perfLoading() const
{
    return m_perf->loading();
}

QString NewInstanceBridge::perfError() const
{
    return m_perf->error();
}

void NewInstanceBridge::refreshPerf()
{
    if (m_source != "optimized" || !m_dialog)
        return;
    const QString mc = selectedMinecraft();
    const QString key = mc + "|" + m_perfLoader;
    if (mc.isEmpty() || key == m_perfShown)
        return;
    m_perfShown = key;
    m_perf->load(mc, m_perfLoader, perfAdded(), perfRemoved());
}

void NewInstanceBridge::reloadPerf()
{
    m_perfShown.clear();
    refreshPerf();
    emit perfChanged();
}

QList<PerformanceMod> NewInstanceBridge::perfAdded() const
{
    QList<PerformanceMod> out;
    auto doc = QJsonDocument::fromJson(APPLICATION->settings()->get("OptimizedModsAdded").toString().toUtf8());
    for (auto entry : doc.array())
    {
        auto o = entry.toObject();
        PerformanceMod mod;
        mod.slug = o["slug"].toString();
        mod.name = o["name"].toString();
        mod.about = o["about"].toString();
        if (!mod.slug.isEmpty())
            out << mod;
    }
    return out;
}

QStringList NewInstanceBridge::perfRemoved() const
{
    QStringList out;
    auto doc = QJsonDocument::fromJson(APPLICATION->settings()->get("OptimizedModsRemoved").toString().toUtf8());
    for (auto entry : doc.array())
        out << entry.toString();
    return out;
}

QVariantList NewInstanceBridge::perfHits() const
{
    QVariantList out;
    auto added = perfAdded();
    for (const auto& hit : m_perf->hits())
    {
        bool have = false;
        for (const auto& mod : m_perf->mods())
            have = have || mod.slug == hit.slug;
        out.append(QVariantMap{{"slug", hit.slug}, {"name", hit.name}, {"about", hit.about}, {"have", have}});
    }
    return out;
}

bool NewInstanceBridge::perfSearching() const
{
    return m_perf->searching();
}

void NewInstanceBridge::searchPerfMods(const QString& text)
{
    m_perf->search(text);
}

void NewInstanceBridge::addPerfMod(const QString& slug, const QString& name, const QString& about)
{
    auto removed = perfRemoved();
    if (removed.removeAll(slug))  // adding back a built-in mod just undoes its removal
        APPLICATION->settings()->set("OptimizedModsRemoved",
                                     QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(removed)).toJson(QJsonDocument::Compact)));
    QJsonArray added;
    bool known = false;
    for (const auto& mod : perfAdded())
    {
        known = known || mod.slug == slug;
        added.append(QJsonObject{{"slug", mod.slug}, {"name", mod.name}, {"about", mod.about}});
    }
    bool builtIn = false;
    for (const auto& mod : PerformanceMods::catalog(m_perfLoader))
        builtIn = builtIn || mod.slug == slug;
    if (!known && !builtIn)
        added.append(QJsonObject{{"slug", slug}, {"name", name}, {"about", about}});
    APPLICATION->settings()->set("OptimizedModsAdded",
                                 QString::fromUtf8(QJsonDocument(added).toJson(QJsonDocument::Compact)));
    m_perf->search(QString());
    reloadPerf();
}

void NewInstanceBridge::removePerfMod(const QString& slug)
{
    QJsonArray added;
    bool wasAdded = false;
    for (const auto& mod : perfAdded())
    {
        if (mod.slug == slug)
        {
            wasAdded = true;
            continue;
        }
        added.append(QJsonObject{{"slug", mod.slug}, {"name", mod.name}, {"about", mod.about}});
    }
    APPLICATION->settings()->set("OptimizedModsAdded",
                                 QString::fromUtf8(QJsonDocument(added).toJson(QJsonDocument::Compact)));
    auto removed = perfRemoved();
    if (!wasAdded && !removed.contains(slug))
        removed << slug;
    APPLICATION->settings()->set("OptimizedModsRemoved",
                                 QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(removed)).toJson(QJsonDocument::Compact)));
    reloadPerf();
}

void NewInstanceBridge::resetPerfMods()
{
    APPLICATION->settings()->set("OptimizedModsAdded", QString("[]"));
    APPLICATION->settings()->set("OptimizedModsRemoved", QString("[]"));
    m_perfOff.clear();
    reloadPerf();
}

void NewInstanceBridge::setPerfLoader(const QString& loader)
{
    if (loader != "fabric" && loader != "forge" && loader != "neoforge")
        return;
    m_perfLoader = loader;
    setToggle(loader == "fabric" ? "fabricFilter" : loader == "forge" ? "forgeFilter" : "neoForgeFilter", true);
    refreshPerf();
    emit perfChanged();
}

void NewInstanceBridge::setPerfMod(const QString& slug, bool on)
{
    m_perfOff.removeAll(slug);
    if (!on)
        m_perfOff.append(slug);
    emit perfChanged();
}

QVariantList NewInstanceBridge::rows() const
{
    auto view = versionView("versionList");
    return rowsOf(view ? view->model() : nullptr);
}

int NewInstanceBridge::currentRow() const
{
    return currentRowOf(versionView("versionList"));
}

QVariantList NewInstanceBridge::loaderRows() const
{
    auto view = versionView("loaderVersionList");
    return rowsOf(view ? view->model() : nullptr);
}

int NewInstanceBridge::loaderRow() const
{
    return currentRowOf(versionView("loaderVersionList"));
}

QVariantMap NewInstanceBridge::toggles() const
{
    QVariantMap out;
    if (auto vanilla = page<VanillaPage>())
        for (auto& name : toggleNames())
            if (auto button = vanilla->findChild<QAbstractButton*>(name))
                out[name] = button->isChecked();
    return out;
}

QString NewInstanceBridge::importText() const
{
    auto import = page<ImportPage>();
    auto edit = import ? import->findChild<QLineEdit*>("modpackEdit") : nullptr;
    return edit ? edit->text() : QString();
}

void NewInstanceBridge::open(const QString& group, const QString& url)
{
    close();
    m_dialog = new NewInstanceDialog(group, url, m_host);
    connect(m_dialog, &NewInstanceDialog::stateChanged, this, &NewInstanceBridge::changed);
    m_source = url.isEmpty() ? "vanilla" : "import";
    m_dialog->container()->selectPage(m_source);
    emit changed();
    emit rowsChanged();
}

void NewInstanceBridge::close()
{
    if (!m_dialog)
        return;
    m_dialog->deleteLater();
    m_dialog = nullptr;
    emit changed();
    emit rowsChanged();
    emit closed();
}

void NewInstanceBridge::selectSource(const QString& id)
{
    bool known = false;
    for (auto& source : sources())
        known = known || source.toMap()["id"].toString() == id;
    if (!m_dialog || !known)
        return;
    m_source = id;
    m_dialog->container()->selectPage(id == "optimized" ? QString("vanilla") : id);
    if (id == "optimized")
    {
        m_perfShown.clear();
        setToggle("snapshotFilter", false);
        setToggle("oldSnapshotFilter", false);
        setToggle("betaFilter", false);
        setToggle("alphaFilter", false);
        setToggle("experimentsFilter", false);
        setToggle("releaseFilter", true);
        setPerfLoader(m_perfLoader);  // also picks the loader on the Vanilla page
    }
    emit changed();
    emit rowsChanged();
}

void NewInstanceBridge::setName(const QString& name)
{
    if (m_dialog)
        m_dialog->setInstName(name);
}

void NewInstanceBridge::setGroup(const QString& group)
{
    if (m_dialog)
        m_dialog->setInstGroup(group);
}

void NewInstanceBridge::pickIcon()
{
    if (!m_dialog)
        return;
    IconPickerDialog dialog(m_host);
    dialog.execWithSelection(m_dialog->iconKey());
    if (dialog.result() == QDialog::Accepted)
        m_dialog->setIconKey(dialog.selectedIconKey);
}

void NewInstanceBridge::selectRow(int row)
{
    selectRow(versionView("versionList"), row);
    emit selectionChanged();
}

void NewInstanceBridge::selectLoaderRow(int row)
{
    selectRow(versionView("loaderVersionList"), row);
    emit selectionChanged();
}

void NewInstanceBridge::setToggle(const QString& name, bool on)
{
    auto vanilla = page<VanillaPage>();
    auto button = vanilla && toggleNames().contains(name)
                      ? vanilla->findChild<QAbstractButton*>(name)
                      : nullptr;
    if (button && button->isChecked() != on)
        button->click();
    emit changed();
    emit rowsChanged();
}

void NewInstanceBridge::refreshVersions()
{
    if (auto vanilla = page<VanillaPage>())
        if (auto button = vanilla->findChild<QAbstractButton*>("refreshBtn"))
            button->click();
}

void NewInstanceBridge::search(const QString& text)
{
    if (auto vanilla = page<VanillaPage>())
        if (auto edit = vanilla->findChild<QLineEdit*>("searchEdit"))
            edit->setText(text);
}

void NewInstanceBridge::setImportText(const QString& text)
{
    if (auto import = page<ImportPage>())
        import->setUrl(text);
    emit changed();
}

void NewInstanceBridge::browseImport()
{
    if (auto import = page<ImportPage>())
        if (auto button = import->findChild<QAbstractButton*>("modpackBtn"))
            button->click();
    emit changed();
}

void NewInstanceBridge::selectPack(int row)
{
    selectRow(packWidget<QAbstractItemView>("packView"), row);
    emit packsChanged();
}

void NewInstanceBridge::searchPacks(const QString& text)
{
    if (auto edit = packWidget<QLineEdit>("searchEdit"))
        edit->setText(text);
    // Platforms with a server-side search have a button; the others filter
    // while typing.
    if (auto button = packWidget<QPushButton>("searchButton"))
        button->click();
}

void NewInstanceBridge::setSort(int index)
{
    if (auto box = packWidget<QComboBox>("sortByBox"))
        box->setCurrentIndex(index);
    emit packsChanged();
}

void NewInstanceBridge::setVersion(int index)
{
    if (auto box = packWidget<QComboBox>("versionSelectionBox"))
        box->setCurrentIndex(index);
    emit packsChanged();
}

void NewInstanceBridge::create()
{
    if (!canCreate())
        return;
    m_dialog->accept();
    auto group = m_dialog->instGroup();
    auto task = m_dialog->extractTask();
    if (m_source == "optimized")
    {
        QList<VanillaCreationTask::ModFile> files;
        for (const auto& mod : m_perf->mods())
            if (mod.available && !m_perfOff.contains(mod.slug))
                files.append({mod.url, mod.filename, mod.sha512, {}});
        if (auto vanilla = dynamic_cast<VanillaCreationTask*>(task))
            vanilla->setMods(files);
    }
    close();
    if (task)
        emit created(task, group);
}

void NewInstanceBridge::openClassic()
{
    auto group = m_dialog ? m_dialog->instGroup() : QString();
    close();
    emit classicRequested(group, QString());
}

QPixmap PackLogoProvider::requestPixmap(const QString& id, QSize* size,
                                        const QSize& requestedSize)
{
    auto pixmap = m_bridge->logo(
        id.section('/', 0, 0).toInt(),
        requestedSize.isValid() ? requestedSize : QSize(64, 64));
    if (size)
        *size = pixmap.size();
    return pixmap;
}
