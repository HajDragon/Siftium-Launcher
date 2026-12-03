#include <QSignalSpy>
#include <QTest>

#include <minecraft/auth/AccountList.h>
#include <minecraft/auth/MinecraftAccount.h>
#include <ui/AccountsBridge.h>

class AccountsBridgeTest : public QObject
{
    Q_OBJECT

    static shared_qobject_ptr<AccountList> makeList()
    {
        return shared_qobject_ptr<AccountList>(new AccountList);
    }

private slots:
    void statusKey_maps_all_states()
    {
        QCOMPARE(AccountsBridge::statusKey(AccountState::Online), QString("ready"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Working), QString("working"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Queued), QString("working"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Offline), QString("offline"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Expired), QString("expired"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Errored), QString("error"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Gone), QString("error"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Disabled), QString("disabled"));
        QCOMPARE(AccountsBridge::statusKey(AccountState::Unchecked), QString("unknown"));
    }

    void validOfflineName_rules()
    {
        QVERIFY(!AccountsBridge::validOfflineName("a", false));
        QVERIFY(!AccountsBridge::validOfflineName(QString(17, 'a'), false));
        QVERIFY(AccountsBridge::validOfflineName("Steve_01", false));
        QVERIFY(!AccountsBridge::validOfflineName(QString::fromUtf8("\xc3\x9c" "n\xc3\xaf"), false));
        QVERIFY(AccountsBridge::validOfflineName(QString::fromUtf8("\xc3\x9c" "n\xc3\xaf"), true));
        QVERIFY(!AccountsBridge::validOfflineName("", true));
    }

    void empty_list()
    {
        AccountsBridge bridge(makeList(), nullptr);
        QVERIFY(bridge.list().isEmpty());
        QVERIFY(!bridge.hasDefault());
    }

    void rows_have_expected_fields()
    {
        auto accounts = makeList();
        accounts->addAccount(MinecraftAccount::createOffline("Steve"));
        accounts->addAccount(MinecraftAccount::createOffline("Alex"));
        accounts->setDefaultAccount(accounts->at(0));
        AccountsBridge bridge(accounts, nullptr);
        auto rows = bridge.list();
        QCOMPARE(rows.size(), 2);
        auto r = rows[0].toMap();
        QCOMPARE(r["profileName"].toString(), QString("Steve"));
        QVERIFY(r["isDefault"].toBool());
        QVERIFY(!rows[1].toMap()["isDefault"].toBool());
        QVERIFY(!r["canRefresh"].toBool());
        QVERIFY(!r["canSkin"].toBool());
        QVERIFY(!r["hasFace"].toBool());
        QVERIFY(!r["id"].toString().isEmpty());
        QVERIFY(bridge.hasDefault());
    }

    void remove_default_clears_flag()
    {
        auto accounts = makeList();
        accounts->addAccount(MinecraftAccount::createOffline("Steve"));
        accounts->addAccount(MinecraftAccount::createOffline("Alex"));
        accounts->setDefaultAccount(accounts->at(0));
        AccountsBridge bridge(accounts, nullptr);
        QSignalSpy spy(&bridge, &AccountsBridge::listChanged);
        bridge.remove(bridge.list()[0].toMap()["id"].toString());
        QVERIFY(spy.count() > 0);
        QCOMPARE(bridge.list().size(), 1);
        QVERIFY(!bridge.hasDefault());
    }

    void clearDefault_and_setDefault()
    {
        auto accounts = makeList();
        accounts->addAccount(MinecraftAccount::createOffline("Steve"));
        accounts->addAccount(MinecraftAccount::createOffline("Alex"));
        AccountsBridge bridge(accounts, nullptr);
        bridge.setDefault(bridge.list()[1].toMap()["id"].toString());
        QVERIFY(bridge.list()[1].toMap()["isDefault"].toBool());
        bridge.clearDefault();
        QVERIFY(!bridge.hasDefault());
    }

    void face_provider_empty_for_unknown_id()
    {
        auto accounts = makeList();
        accounts->addAccount(MinecraftAccount::createOffline("Steve"));
        AccountsBridge bridge(accounts, nullptr);
        AccountFaceProvider provider(&bridge);
        QSize size;
        QVERIFY(provider.requestPixmap("nope/1", &size, {}).isNull());
        // Offline accounts have no skin, so there is no head either.
        QVERIFY(provider.requestPixmap(bridge.list()[0].toMap()["id"].toString() + "/1", &size, {}).isNull());
    }

    void addOffline_adds_account_and_becomes_default_when_first()
    {
        AccountsBridge bridge(makeList(), nullptr);
        QSignalSpy ok(&bridge, &AccountsBridge::loginSucceeded);
        bridge.addOffline("Steve", false);
        QVERIFY(ok.count() > 0 || ok.wait(5000));
        QCOMPARE(bridge.list().size(), 1);
        QVERIFY(bridge.hasDefault());
    }

    void addOffline_second_does_not_change_default()
    {
        AccountsBridge bridge(makeList(), nullptr);
        QSignalSpy ok(&bridge, &AccountsBridge::loginSucceeded);
        bridge.addOffline("Steve", false);
        QVERIFY(ok.count() > 0 || ok.wait(5000));
        ok.clear();
        bridge.addOffline("Alex", false);
        QVERIFY(ok.count() > 0 || ok.wait(5000));
        QCOMPARE(bridge.list().size(), 2);
        QVERIFY(bridge.list()[0].toMap()["isDefault"].toBool());
        QVERIFY(!bridge.list()[1].toMap()["isDefault"].toBool());
    }

    void addOffline_invalid_name_sets_error_and_adds_nothing()
    {
        AccountsBridge bridge(makeList(), nullptr);
        bridge.addOffline("a", false);
        QCOMPARE(bridge.loginState(), QString("error"));
        QVERIFY(!bridge.loginMessage().isEmpty());
        QVERIFY(bridge.list().isEmpty());
    }

    void cancel_then_restart_resets_state()
    {
        AccountsBridge bridge(makeList(), nullptr);
        bridge.showCode(QUrl("https://example.com/link"), "ABCD", 900);
        QCOMPARE(bridge.loginState(), QString("code"));
        QCOMPARE(bridge.loginCode(), QString("ABCD"));
        QCOMPARE(bridge.loginExpires(), 900);
        bridge.cancelLogin();
        QCOMPARE(bridge.loginState(), QString("idle"));
        QVERIFY(bridge.loginCode().isEmpty());
        QVERIFY(bridge.list().isEmpty());
    }
};

QTEST_MAIN(AccountsBridgeTest)

#include "AccountsBridge_test.moc"
