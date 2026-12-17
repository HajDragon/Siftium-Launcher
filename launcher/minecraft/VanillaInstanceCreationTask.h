#pragma once

#include "InstanceCreationTask.h"
#include "BaseVersion.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <utility>

class VanillaCreationTask : public InstanceCreationTask
{
    Q_OBJECT
public:
    VanillaCreationTask(BaseVersionPtr version)
        : InstanceCreationTask(), m_version(std::move(version))
    {
    }
    VanillaCreationTask(BaseVersionPtr version, QString loader,
                        BaseVersionPtr loader_version);

    bool createInstance() override;

    /** A mod file to download into the new instance's mods folder. */
    struct ModFile
    {
        QString url;
        QString filename;
        QByteArray sha512;
        /** Used when sha512 is empty (CurseForge only gives SHA-1). */
        QByteArray sha1;
    };
    void setMods(QList<ModFile> mods) { m_mods = std::move(mods); }

private:
    bool downloadMods();

    QList<ModFile> m_mods;

    // Version to update to / create of the instance.
    BaseVersionPtr m_version;

    bool m_using_loader = false;
    QString m_loader;
    BaseVersionPtr m_loader_version;
};
