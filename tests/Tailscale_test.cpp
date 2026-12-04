#include <QTest>

#include <servers/Tailscale.h>

using Tailscale::State;

class TailscaleTest : public QObject
{
    Q_OBJECT

private slots:
    void test_ready()
    {
        // Trimmed `tailscale status --json` of a signed-in machine.
        auto status = Tailscale::parseStatus(
            "{\"BackendState\": \"Running\", \"Self\": {"
            "\"DNSName\": \"gaming-pc.tail1234.ts.net.\","
            "\"TailscaleIPs\": [\"fd7a:115c:a1e0::1\", \"100.101.102.103\"]}}");
        QCOMPARE(status.state, State::Ready);
        QCOMPARE(status.ip, QString("100.101.102.103"));
        QCOMPARE(status.dnsName, QString("gaming-pc.tail1234.ts.net"));
    }

    void test_needsLogin()
    {
        auto status = Tailscale::parseStatus(
            "{\"BackendState\": \"NeedsLogin\", \"Self\": {\"TailscaleIPs\": null}}");
        QCOMPARE(status.state, State::NeedsLogin);
        QVERIFY(status.ip.isEmpty());
        QCOMPARE(Tailscale::parseStatus("{\"BackendState\": \"NeedsMachineAuth\"}").state,
                 State::NeedsLogin);
    }

    void test_runningWithoutIPv4()
    {
        auto status = Tailscale::parseStatus(
            "{\"BackendState\": \"Running\", \"Self\": {\"TailscaleIPs\": [\"fd7a:115c:a1e0::1\"]}}");
        QCOMPARE(status.state, State::NeedsLogin);
    }

    void test_notRunning()
    {
        QCOMPARE(Tailscale::parseStatus("{\"BackendState\": \"Stopped\"}").state, State::NotRunning);
        // The CLI prints an error, not JSON, when tailscaled is down.
        QCOMPARE(Tailscale::parseStatus("failed to connect to local tailscaled; it doesn't appear to be running\n").state,
                 State::NotRunning);
        QCOMPARE(Tailscale::parseStatus("").state, State::NotRunning);
    }
};

QTEST_GUILESS_MAIN(TailscaleTest)

#include "Tailscale_test.moc"
