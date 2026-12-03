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

#include "AccountsBridge.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QRegularExpression>

#include "Application.h"
#include "BuildConfig.h"
#include "DesktopServices.h"
#include "minecraft/services/SkinDelete.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/dialogs/SkinUploadDialog.h"

AccountsBridge::AccountsBridge(shared_qobject_ptr<AccountList> accounts,
                               QWidget* dialogParent)
    : QObject(dialogParent), m_accounts(accounts), m_parent(dialogParent)
{
    connect(m_accounts.get(), &AccountList::listChanged, this,
            &AccountsBridge::rebuild);
    connect(m_accounts.get(), &AccountList::listActivityChanged, this,
            &AccountsBridge::rebuild);
    connect(m_accounts.get(), &AccountList::defaultAccountChanged, this,
            &AccountsBridge::rebuild);
    rebuild();
}

QString AccountsBridge::statusKey(AccountState state)
{
    switch (state)
    {
        case AccountState::Online:
            return "ready";
        case AccountState::Working:
        case AccountState::Queued:
            return "working";
        case AccountState::Offline:
            return "offline";
        case AccountState::Expired:
            return "expired";
        case AccountState::Errored:
        case AccountState::Gone:
            return "error";
        case AccountState::Disabled:
            return "disabled";
        case AccountState::Unchecked:
            break;
    }
    return "unknown";
}

bool AccountsBridge::validOfflineName(const QString& name,
                                      bool ignoreGuidelines)
{
    if (name.isEmpty())
        return false;
    if (ignoreGuidelines)
        return true;
    static const QRegularExpression regex("^[a-zA-Z0-9_]{2,16}$");
    return regex.match(name).hasMatch();
}

void AccountsBridge::rebuild()
{
    m_revision++;
    m_list.clear();
    auto def = m_accounts->defaultAccount();
    for (int i = 0; i < m_accounts->count(); i++)
    {
        auto account = m_accounts->at(i);
        QVariantMap row;
        row["id"] = account->internalId();
        row["profileName"] = account->profileName().isEmpty()
                                 ? account->accountDisplayString()
                                 : account->profileName();
        row["name"] = account->accountDisplayString();
        row["type"] = account->typeString();
        row["status"] = statusKey(account->accountState());
        row["statusText"] =
            m_accounts
                ->data(m_accounts->index(i, AccountList::StatusColumn),
                       Qt::DisplayRole)
                .toString();
        row["isDefault"] = def == account;
        bool ready = !account->isActive();
        row["busy"] = !ready;
        row["canRefresh"] = ready && !account->isOffline();
        row["canSkin"] = ready && !account->isOffline();
        row["hasFace"] = !account->getFace().isNull();
        row["rev"] = m_revision;
        m_list.append(row);
    }
    emit listChanged();
}

QVariantList AccountsBridge::list() const
{
    return m_list;
}

bool AccountsBridge::hasDefault() const
{
    return m_accounts->defaultAccount() != nullptr;
}

bool AccountsBridge::supportsMicrosoft() const
{
    // No Application in tests; there Microsoft counts as unsupported.
    auto app = dynamic_cast<Application*>(QCoreApplication::instance());
    return app && (app->capabilities() & Application::SupportsMSA);
}

MinecraftAccountPtr AccountsBridge::account(const QString& id) const
{
    for (int i = 0; i < m_accounts->count(); i++)
        if (m_accounts->at(i)->internalId() == id)
            return m_accounts->at(i);
    return nullptr;
}

void AccountsBridge::setDefault(const QString& id)
{
    auto acct = account(id);
    if (acct && !acct->isActive())
        m_accounts->setDefaultAccount(acct);
}

void AccountsBridge::clearDefault()
{
    m_accounts->setDefaultAccount(nullptr);
}

void AccountsBridge::refresh(const QString& id)
{
    auto acct = account(id);
    if (acct && !acct->isActive() && !acct->isOffline())
        m_accounts->requestRefresh(id);
}

void AccountsBridge::remove(const QString& id)
{
    for (int i = 0; i < m_accounts->count(); i++)
        if (m_accounts->at(i)->internalId() == id)
        {
            if (!m_accounts->at(i)->isActive())
                m_accounts->removeAccount(m_accounts->index(i, 0));
            return;
        }
}

void AccountsBridge::uploadSkin(const QString& id)
{
    if (auto acct = account(id))
    {
        SkinUploadDialog dialog(acct, m_parent);
        dialog.exec();
    }
}

void AccountsBridge::deleteSkin(const QString& id)
{
    auto acct = account(id);
    if (!acct)
        return;
    ProgressDialog prog(m_parent);
    auto task = std::make_shared<SkinDelete>(this, acct->accessToken());
    if (prog.execWithTask((Task*)task.get()) != QDialog::Accepted)
        CustomMessageBox::selectable(m_parent, tr("Skin Delete"),
                                     tr("Failed to delete current skin!"),
                                     QMessageBox::Warning)
            ->exec();
}

// ---------- login ----------

void AccountsBridge::setLogin(const QString& state, const QString& message)
{
    m_loginState = state;
    m_loginMessage = message;
    if (state == "idle" || state == "working" || state == "error")
    {
        m_loginUri.clear();
        m_loginCode.clear();
        m_loginExpires = 0;
    }
    emit loginChanged();
}

void AccountsBridge::fail(const QString& message)
{
    m_task.reset();
    setLogin("error", message);
}

void AccountsBridge::showCode(const QUrl& uri, const QString& code,
                              int expiresIn)
{
    m_loginUri = uri.toString();
    m_loginCode = code;
    m_loginExpires = expiresIn;
    m_loginState = "code";
    m_loginMessage = tr("Open the link and enter the code to sign in.");
    emit loginChanged();
}

void AccountsBridge::cancelLogin()
{
    if (m_task)
        m_task->disconnect(this);
    m_task.reset();
    setLogin("idle");
}

void AccountsBridge::openLoginUri()
{
    DesktopServices::openUrl(QUrl(m_loginUri));
    QGuiApplication::clipboard()->setText(m_loginCode);
}

void AccountsBridge::runLogin(MinecraftAccountPtr account,
                              shared_qobject_ptr<AccountTask> task)
{
    m_task = task;
    setLogin("working", tr("Signing in…"));
    connect(task.get(), &Task::status, this, [this](const QString& status) {
        if (m_loginState == "working")
        {
            m_loginMessage = status;
            emit loginChanged();
        }
    });
    connect(task.get(), &Task::failed, this,
            [this](const QString& reason) { fail(reason); });
    connect(task.get(), &Task::succeeded, this, [this, account]() {
        m_task.reset();
        m_accounts->addAccount(account);
        if (m_accounts->count() == 1)
            m_accounts->setDefaultAccount(account);
        setLogin("idle");
        emit loginSucceeded();
    });
    connect(task.get(), &AccountTask::showVerificationUriAndCode, this,
            [this](const QUrl& uri, const QString& code, int expiresIn) {
                showCode(uri, code, expiresIn);
            });
    connect(task.get(), &AccountTask::hideVerificationUriAndCode, this,
            [this]() {
                if (m_loginState == "code")
                    setLogin("working", tr("Signing in…"));
            });
    task->start();
}

void AccountsBridge::startMicrosoft()
{
    if (m_task)
        return;
    if (BuildConfig.BUILD_PLATFORM == "osx64")
        return fail(
            tr("Microsoft accounts are only usable on macOS 10.13 or newer, "
               "with fully updated %1.\n\n"
               "Please update both your operating system and %1.")
                .arg(BuildConfig.LAUNCHER_NAME));
    auto account = MinecraftAccount::createBlankMSA();
    runLogin(account, account->loginMSA());
}

void AccountsBridge::addOffline(const QString& name, bool ignoreGuidelines)
{
    if (m_task)
        return;
    if (!m_accounts->drmCheck())
        return fail(
            tr("You must add a Microsoft account that owns Minecraft before "
               "you can add an offline account."));
    if (!validOfflineName(name, ignoreGuidelines))
        return fail(tr("Use 2 to 16 letters, digits or underscores."));
    auto account = MinecraftAccount::createOffline(name);
    runLogin(account, account->loginOffline());
}

void AccountsBridge::addAuthlib(const QString& url, const QString& email,
                                const QString& password)
{
    if (m_task)
        return;
    if (!m_accounts->drmCheck())
        return fail(
            tr("You must add a Microsoft account that owns Minecraft before "
               "you can add an Authlib Injector account."));
    if (url.isEmpty() || email.isEmpty() || password.isEmpty())
        return fail(tr("Enter the base URL, your email and your password."));
    auto account =
        MinecraftAccount::createAuthlibInjectorFromUsername(email, url);
    runLogin(account, account->login(password));
}

QPixmap AccountFaceProvider::requestPixmap(const QString& id, QSize* size,
                                           const QSize&)
{
    QPixmap face;
    if (auto account = m_accounts->account(id.section('/', 0, 0)))
        face = account->getFace();
    if (size)
        *size = face.size();
    return face;
}

