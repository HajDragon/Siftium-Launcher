#include <QListView>
#include <QStandardItemModel>
#include <QTest>
#include <QTreeView>

#include <ui/NewInstanceBridge.h>

class NewInstanceBridgeTest : public QObject
{
    Q_OBJECT

    static QStandardItemModel* makeModel(QObject* parent)
    {
        auto model = new QStandardItemModel(parent);
        model->setColumnCount(2);
        model->appendRow({new QStandardItem("1.21"), new QStandardItem("release")});
        model->appendRow({new QStandardItem("24w10a"), new QStandardItem("snapshot")});
        return model;
    }

private slots:
    void rowsOf_null_and_empty_model_are_empty()
    {
        QVERIFY(NewInstanceBridge::rowsOf(nullptr).isEmpty());
        QStandardItemModel empty;
        QVERIFY(NewInstanceBridge::rowsOf(&empty).isEmpty());
    }

    void rowsOf_lists_every_column_as_text()
    {
        QStandardItemModel* model = makeModel(this);
        auto rows = NewInstanceBridge::rowsOf(model);
        QCOMPARE(rows.size(), 2);
        auto second = rows[1].toMap();
        QCOMPARE(second["name"].toString(), QString("24w10a"));
        QCOMPARE(second["cols"].toStringList(), QStringList({"24w10a", "snapshot"}));
    }

    void currentRowOf_is_minus_one_without_selection()
    {
        QTreeView view;
        QVERIFY(NewInstanceBridge::currentRowOf(nullptr) == -1);
        view.setModel(makeModel(&view));
        view.setCurrentIndex(QModelIndex());
        QCOMPARE(NewInstanceBridge::currentRowOf(&view), -1);
    }

    void selectRow_selects_a_valid_row_and_ignores_others()
    {
        QListView view;
        view.setModel(makeModel(&view));
        NewInstanceBridge::selectRow(&view, 1);
        QCOMPARE(NewInstanceBridge::currentRowOf(&view), 1);
        NewInstanceBridge::selectRow(&view, 7);
        NewInstanceBridge::selectRow(&view, -3);
        NewInstanceBridge::selectRow(nullptr, 0);
        QCOMPARE(NewInstanceBridge::currentRowOf(&view), 1);
    }

    void packRowsOf_uses_display_text_or_the_title_role()
    {
        auto model = new QStandardItemModel(this);
        auto plain = new QStandardItem("Plain pack");
        plain->setToolTip("tooltip summary");
        auto titled = new QStandardItem();
        titled->setData("Titled pack", 257);
        titled->setData("custom summary", 258);
        model->appendRow(plain);
        model->appendRow(titled);
        auto rows = NewInstanceBridge::packRowsOf(model);
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows[0].toMap()["name"].toString(), QString("Plain pack"));
        QCOMPARE(rows[0].toMap()["summary"].toString(), QString("tooltip summary"));
        QCOMPARE(rows[1].toMap()["name"].toString(), QString("Titled pack"));
        QCOMPARE(rows[1].toMap()["summary"].toString(), QString("custom summary"));
        QVERIFY(NewInstanceBridge::packRowsOf(nullptr).isEmpty());
    }

    void toggle_names_match_the_vanilla_page()
    {
        auto names = NewInstanceBridge::toggleNames();
        QVERIFY(names.contains("releaseFilter"));
        QVERIFY(names.contains("fabricFilter"));
        QCOMPARE(names.size(), 12);
    }
};

QTEST_MAIN(NewInstanceBridgeTest)

#include "NewInstanceBridge_test.moc"
