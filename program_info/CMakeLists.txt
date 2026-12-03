if(UNIX)
    find_package(PkgConfig)
    if(PkgConfig_FOUND)
        pkg_search_module(SCDOC scdoc)
        if(SCDOC_FOUND)
            pkg_get_variable(SCDOC_SCDOC scdoc scdoc)
        endif()
    endif()
endif()

set(Launcher_CommonName "Siftium")

set(Launcher_Copyright "Siftium Contributors\\n© PolyMC Contributors\\n© 2012-2021 MultiMC Contributors")
set(Launcher_Copyright "${Launcher_Copyright}" PARENT_SCOPE)
set(Launcher_Domain "siftium" PARENT_SCOPE)
set(Launcher_Name "${Launcher_CommonName}" PARENT_SCOPE)
set(Launcher_DisplayName "Siftium Launcher" PARENT_SCOPE)
set(Launcher_UserAgent "${Launcher_CommonName}/${Launcher_VERSION_NAME}" PARENT_SCOPE)
set(Launcher_ConfigFile "siftium.cfg" PARENT_SCOPE)
set(Launcher_Git "https://github.com/HajDragon/Siftium-Launcher" PARENT_SCOPE)
set(Launcher_DesktopFileName "org.siftium.Siftium.desktop" PARENT_SCOPE)

set(Launcher_Desktop "program_info/org.siftium.Siftium.desktop" PARENT_SCOPE)
set(Launcher_MetaInfo "program_info/org.siftium.Siftium.metainfo.xml" PARENT_SCOPE)
set(Launcher_SVG "program_info/org.siftium.Siftium.svg" PARENT_SCOPE)
set(Launcher_Branding_ICNS "program_info/siftium.icns" PARENT_SCOPE)
set(Launcher_Branding_ICO "program_info/siftium.ico")
set(Launcher_Branding_ICO "${Launcher_Branding_ICO}" PARENT_SCOPE)
set(Launcher_Branding_WindowsRC "program_info/siftium.rc" PARENT_SCOPE)
set(Launcher_Branding_WindowsManifest "program_info/siftium.manifest" PARENT_SCOPE)
set(Launcher_Branding_LogoQRC "program_info/siftium.qrc" PARENT_SCOPE)

set(Launcher_Portable_File "program_info/portable.txt" PARENT_SCOPE)

configure_file(org.siftium.Siftium.desktop.in org.siftium.Siftium.desktop)
configure_file(org.siftium.Siftium.metainfo.xml.in org.siftium.Siftium.metainfo.xml)
configure_file(siftium.rc.in siftium.rc @ONLY)
configure_file(siftium.manifest.in siftium.manifest @ONLY)
configure_file(siftium.ico siftium.ico COPYONLY)
configure_file(win_install.nsi.in win_install.nsi @ONLY)

if(SCDOC_FOUND)
    set(in_scd "${CMAKE_CURRENT_SOURCE_DIR}/siftium.6.scd")
    set(out_man "${CMAKE_CURRENT_BINARY_DIR}/siftium.6")
    add_custom_command(
        DEPENDS "${in_scd}"
        OUTPUT "${out_man}"
        COMMAND ${SCDOC_SCDOC} < "${in_scd}" > "${out_man}"
    )
    add_custom_target(man ALL DEPENDS ${out_man})
    set(Launcher_ManPage "program_info/siftium.6" PARENT_SCOPE)
endif()
