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
#include <QUrl>
#include <QVariantList>

#include "QObjectPtr.h"
#include "minecraft/auth/AccountData.h"
#include "minecraft/auth/AccountList.h"
#include "minecraft/auth/AccountTask.h"
#include "minecraft/auth/MinecraftAccount.h"

class QWidget;

/**
 * Bridge between the liquid glass Accounts page (ui/glass/AccountsView.qml)
 * and AccountList, exposed to QML as `accounts`. It also runs the Microsoft,
 * Offline and Authlib logins that the classic modal dialogs used to run.
 */
class AccountsBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)
    Q_PROPERTY(bool hasDefault READ hasDefault NOTIFY listChanged)
    Q_PROPERTY(bool supportsMicrosoft READ supportsMicrosoft CONSTANT)
    Q_PROPERTY(QString loginState READ loginState NOTIFY loginChanged)
    Q_PROPERTY(QString loginMessage READ loginMessage NOTIFY loginChanged)
    Q_PROPERTY(QString loginUri READ loginUri NOTIFY loginChanged)
    Q_PROPERTY(QString loginCode READ loginCode NOTIFY loginChanged)
    Q_PROPERTY(int loginExpires READ loginExpires NOTIFY loginChanged)

public:
    AccountsBridge(shared_qobject_ptr<AccountList> accounts,
                   QWidget* dialogParent);

    /** One map per account: id, profileName, name, type, status, statusText,
     * isDefault, busy, canRefresh, canSkin, hasFace, rev. */
    QVariantList list() const;
    bool hasDefault() const;
    bool supportsMicrosoft() const;

    /** ready|working|offline|expired|error|disabled|unknown */
    static QString statusKey(AccountState state);
    Q_INVOKABLE static bool validOfflineName(const QString& name,
                                             bool ignoreGuidelines);
    MinecraftAccountPtr account(const QString& id) const;

    Q_INVOKABLE void setDefault(const QString& id);
    Q_INVOKABLE void clearDefault();
    Q_INVOKABLE void refresh(const QString& id);
    Q_INVOKABLE void remove(const QString& id);
    Q_INVOKABLE void uploadSkin(const QString& id);
    Q_INVOKABLE void deleteSkin(const QString& id);

    QString loginState() const { return m_loginState; }
    QString loginMessage() const { return m_loginMessage; }
    QString loginUri() const { return m_loginUri; }
    QString loginCode() const { return m_loginCode; }
    int loginExpires() const { return m_loginExpires; }

    Q_INVOKABLE void startMicrosoft();
    Q_INVOKABLE void addOffline(const QString& name, bool ignoreGuidelines);
    Q_INVOKABLE void addAuthlib(const QString& url, const QString& email,
                                const QString& password);
    /** Stops a running login and returns to idle. */
    Q_INVOKABLE void cancelLogin();
    /** Opens the verification link and copies the code. */
    Q_INVOKABLE void openLoginUri();
    void showCode(const QUrl& uri, const QString& code, int expiresIn);

signals:
    void listChanged();
    void loginChanged();
    void loginSucceeded();

private:
    void rebuild();
    void setLogin(const QString& state, const QString& message = QString());
    void runLogin(MinecraftAccountPtr account,
                  shared_qobject_ptr<AccountTask> task);
    void fail(const QString& message);

    shared_qobject_ptr<AccountList> m_accounts;
    QWidget* m_parent;
    QVariantList m_list;
    int m_revision = 0;

    QString m_loginState = "idle";
    QString m_loginMessage;
    QString m_loginUri;
    QString m_loginCode;
    int m_loginExpires = 0;
    shared_qobject_ptr<AccountTask> m_task;
};

/** "image://accountface/<id>/<rev>"; empty when the account has no skin. */
class AccountFaceProvider : public QQuickImageProvider
{
public:
    explicit AccountFaceProvider(AccountsBridge* accounts)
        : QQuickImageProvider(QQuickImageProvider::Pixmap), m_accounts(accounts)
    {
    }
    QPixmap requestPixmap(const QString& id, QSize* size,
                          const QSize& requestedSize) override;

private:
    AccountsBridge* m_accounts;
};
