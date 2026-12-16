#include "VanillaInstanceCreationTask.h"

#include <memory>
#include <utility>

#include <QCryptographicHash>
#include <QEventLoop>

#include "Application.h"
#include "FileSystem.h"
#include "net/ChecksumValidator.h"
#include "net/Download.h"
#include "net/NetJob.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "settings/INISettingsObject.h"

VanillaCreationTask::VanillaCreationTask(BaseVersionPtr version, QString loader,
                                         BaseVersionPtr loader_version)
    : InstanceCreationTask(),
      m_version(std::move(version)),
      m_using_loader(true),
      m_loader(std::move(loader)),
      m_loader_version(std::move(loader_version))
{
}

bool VanillaCreationTask::createInstance()
{
    setStatus(tr("Creating instance from version %1").arg(m_version->name()));

    auto instance_settings = std::make_shared<INISettingsObject>(
        FS::PathCombine(m_stagingPath, "instance.cfg"));
    instance_settings->suspendSave();
    {
        MinecraftInstance inst(m_globalSettings, instance_settings,
                               m_stagingPath);
        auto components = inst.getPackProfile();
        components->buildingFromScratch();
        components->setComponentVersion("net.minecraft",
                                        m_version->descriptor(), true);
        if (m_using_loader)
        {
            components->setComponentVersion(m_loader,
                                            m_loader_version->descriptor());
        }

        inst.setName(name());
        inst.setIconKey(m_instIcon);
    }
    instance_settings->resumeSave();

    return m_mods.isEmpty() || downloadMods();
}

bool VanillaCreationTask::downloadMods()
{
    setStatus(tr("Downloading mods..."));
    NetJob::Ptr job{new NetJob(tr("Mod download"), APPLICATION->network())};
    for (const auto& mod : std::as_const(m_mods))
    {
        auto path = FS::PathCombine(m_stagingPath, ".minecraft", "mods", mod.filename);
        auto download = Net::Download::makeFile(QUrl(mod.url), path);
        if (!mod.sha512.isEmpty())
            download->addValidator(new Net::ChecksumValidator(
                QCryptographicHash::Sha512, mod.sha512));
        else if (!mod.sha1.isEmpty())
            download->addValidator(new Net::ChecksumValidator(
                QCryptographicHash::Sha1, mod.sha1));
        job->addNetAction(download);
    }

    QEventLoop loop;
    connect(job.get(), &NetJob::finished, &loop, &QEventLoop::quit);
    connect(job.get(), &NetJob::progress, this, &Task::setProgress);
    connect(this, &Task::aborted, &loop, &QEventLoop::quit);
    job->start();
    loop.exec();

    if (!job->wasSuccessful())
    {
        setError(job->failReason());
        return false;
    }
    return true;
}

#include "moc_VanillaInstanceCreationTask.cpp"
