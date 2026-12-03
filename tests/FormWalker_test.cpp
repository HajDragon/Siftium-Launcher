#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QRadioButton>
#include <QGridLayout>
#include <QSpinBox>
#include <QStringListModel>
#include <QTabWidget>
#include <QTest>
#include <QVBoxLayout>

#include <ui/FormWalker.h>

// All fields of a walk, flattened.
static QVariantList fields(QWidget* page)
{
    QVariantList result;
    for (auto& section : FormWalker::walk(page))
        result << section.toMap()["fields"].toList();
    return result;
}

static QVariantMap field(QWidget* page, int id)
{
    for (auto& f : fields(page))
        if (f.toMap()["id"].toInt() == id)
            return f.toMap();
    return {};
}

class FormWalkerTest : public QObject
{
    Q_OBJECT

private slots:
    void walksFormLayout()
    {
        QWidget page;
        auto form = new QFormLayout(&page);
        auto spin = new QSpinBox;
        spin->setRange(512, 65536);
        spin->setSuffix(" MiB");
        form->addRow("Max &memory:", spin);

        auto sections = FormWalker::walk(&page);
        QCOMPARE(sections.size(), 1);
        auto section = sections[0].toMap();
        QCOMPARE(section["title"].toString(), QString());
        auto list = section["fields"].toList();
        QCOMPARE(list.size(), 1);
        auto f = list[0].toMap();
        QCOMPARE(f["type"].toString(), QString("number"));
        QCOMPARE(f["label"].toString(), QString("Max memory"));
        QCOMPARE(f["min"].toInt(), 512);
        QCOMPARE(f["suffix"].toString(), QString(" MiB"));
    }

    void groupBoxAndTabs()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto tabs = new QTabWidget;
        layout->addWidget(tabs);
        auto features = new QWidget;
        auto featuresLayout = new QVBoxLayout(features);
        auto group = new QGroupBox("Updates");
        group->setCheckable(true);
        group->setChecked(true);
        auto groupLayout = new QVBoxLayout(group);
        groupLayout->addWidget(new QCheckBox("Auto-check"));
        featuresLayout->addWidget(group);
        tabs->addTab(features, "Features");
        auto ui = new QWidget;
        auto uiLayout = new QVBoxLayout(ui);
        uiLayout->addWidget(new QComboBox);
        tabs->addTab(ui, "UI");

        auto sections = FormWalker::walk(&page);
        bool sawUpdates = false, sawUi = false;
        for (auto& s : sections)
        {
            auto section = s.toMap();
            auto list = section["fields"].toList();
            if (section["title"].toString() == "Updates")
            {
                sawUpdates = true;
                QCOMPARE(section["tab"].toString(), QString("Features"));
                QVERIFY(section["checkable"].toBool());
                QVERIFY(section["checked"].toBool());
                QCOMPARE(list.size(), 1);
                QCOMPARE(list[0].toMap()["label"].toString(), QString("Auto-check"));
            }
            if (section["tab"].toString() == "UI")
            {
                sawUi = true;
                QCOMPARE(list.size(), 1);
                QCOMPARE(list[0].toMap()["type"].toString(), QString("choice"));
            }
        }
        QVERIFY(sawUpdates);
        QVERIFY(sawUi);
    }

    void skipsHidden()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto visible = new QLineEdit;
        auto hidden = new QLineEdit;
        layout->addWidget(visible);
        layout->addWidget(hidden);
        hidden->hide();
        auto controls = FormWalker::controls(&page);
        QVERIFY(controls.contains(visible));
        QVERIFY(!controls.contains(hidden));
    }

    void rowsShareHBox()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto row = new QHBoxLayout;
        auto edit = new QLineEdit;
        auto browse = new QPushButton("Browse");
        row->addWidget(edit);
        row->addWidget(browse);
        layout->addLayout(row);
        layout->addWidget(new QCheckBox("Other"));

        auto controls = FormWalker::controls(&page);
        auto e = field(&page, controls.indexOf(edit));
        auto b = field(&page, controls.indexOf(browse));
        auto o = field(&page, 2);
        QCOMPARE(e["row"].toInt(), b["row"].toInt());
        QVERIFY(o["row"].toInt() != e["row"].toInt());
        QCOMPARE(b["type"].toString(), QString("button"));
    }

    void setClampsSpin()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto spin = new QSpinBox;
        spin->setRange(512, 65536);
        layout->addWidget(spin);
        QVERIFY(FormWalker::set(&page, 0, 999999));
        QCOMPARE(field(&page, 0)["value"].toInt(), 65536);
    }

    void enableFollowsToggle()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto check = new QCheckBox("Use custom");
        auto edit = new QLineEdit;
        edit->setEnabled(false);
        QObject::connect(check, &QCheckBox::toggled, edit, &QLineEdit::setEnabled);
        layout->addWidget(check);
        layout->addWidget(edit);

        QVERIFY(!FormWalker::set(&page, 1, "x"));
        QVERIFY(!field(&page, 1)["enabled"].toBool());
        QVERIFY(FormWalker::set(&page, 0, true));
        QVERIFY(field(&page, 1)["enabled"].toBool());
        QVERIFY(FormWalker::set(&page, 1, "x"));
        QCOMPARE(edit->text(), QString("x"));
    }

    void setEditableCombo()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto combo = new QComboBox;
        combo->setEditable(true);
        combo->addItems({"a", "b"});
        layout->addWidget(combo);
        QVERIFY(FormWalker::set(&page, 0, "custom"));
        auto f = field(&page, 0);
        QCOMPARE(f["value"].toString(), QString("custom"));
        QVERIFY(f["editable"].toBool());
        QCOMPARE(f["items"].toStringList(), QStringList({"a", "b"}));
    }

    void clickFiresButton()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto button = new QPushButton("Detect");
        layout->addWidget(button);
        int clicks = 0;
        QObject::connect(button, &QPushButton::clicked, [&] { clicks++; });
        QVERIFY(FormWalker::click(&page, 0));
        QCOMPARE(clicks, 1);
        QVERIFY(!FormWalker::click(&page, 5));
    }

    void passwordAndList()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        auto password = new QLineEdit;
        password->setEchoMode(QLineEdit::Password);
        auto view = new QListView;
        auto model = new QStringListModel({"en", "nl"}, view);
        view->setModel(model);
        layout->addWidget(password);
        layout->addWidget(view);

        QVERIFY(field(&page, 0)["password"].toBool());
        QVERIFY(FormWalker::set(&page, 1, 1));
        auto f = field(&page, 1);
        QCOMPARE(f["type"].toString(), QString("list"));
        QCOMPARE(f["value"].toInt(), 1);
        QCOMPARE(f["items"].toStringList(), QStringList({"en", "nl"}));
    }
    void gridRowOrder()
    {
        QWidget page;
        auto grid = new QGridLayout(&page);
        auto browse = new QPushButton("...");
        auto edit = new QLineEdit;
        auto label = new QLabel("Instances:");
        // Added out of order, like Siftium's .ui files do.
        grid->addWidget(browse, 0, 2);
        grid->addWidget(label, 0, 0);
        grid->addWidget(edit, 0, 1);
        grid->addWidget(new QCheckBox("Below"), 1, 0);

        auto controls = FormWalker::controls(&page);
        QCOMPARE(controls.indexOf(edit), 0);
        QCOMPARE(controls.indexOf(browse), 1);
        auto e = field(&page, 0);
        QCOMPARE(e["label"].toString(), QString("Instances"));
        QCOMPARE(e["row"].toInt(), field(&page, 1)["row"].toInt());
    }

    void radioIsMarked()
    {
        QWidget page;
        auto layout = new QVBoxLayout(&page);
        layout->addWidget(new QRadioButton("By name"));
        layout->addWidget(new QCheckBox("Check"));
        QVERIFY(field(&page, 0)["radio"].toBool());
        QVERIFY(!field(&page, 1)["radio"].toBool());
    }
    void labelsBeforeButtonStayNotes()
    {
        // StoragePage: "Mods:" | "12 MiB" | [Go to Mods]
        QWidget page;
        auto grid = new QGridLayout(&page);
        grid->addWidget(new QLabel("Mods:"), 0, 0);
        grid->addWidget(new QLabel("12 MiB"), 0, 1);
        grid->addWidget(new QPushButton("Go to Mods"), 0, 2);

        auto list = fields(&page);
        QCOMPARE(list.size(), 3);
        QCOMPARE(list[0].toMap()["type"].toString(), QString("note"));
        QCOMPARE(list[0].toMap()["text"].toString(), QString("Mods"));
        QCOMPARE(list[1].toMap()["text"].toString(), QString("12 MiB"));
        QCOMPARE(list[2].toMap()["type"].toString(), QString("button"));
        QCOMPARE(list[0].toMap()["row"].toInt(), list[2].toMap()["row"].toInt());
    }
};

QTEST_MAIN(FormWalkerTest)

#include "FormWalker_test.moc"
