{ stdenv
, lib
, cmake
, ninja
, jdk8
, gamemode
, zlib
, file
, qtbase
, quazip
, kdePackages
, qtcharts
, qtwebsockets
, qtwayland
  # flake
, self
, version
, tomlplusplus
, msaClientID ? ""
, gamemodeSupport ? stdenv.isLinux
, enableLTO ? false
}:

stdenv.mkDerivation {
  pname = "siftium-unwrapped";
  inherit version;

  src = lib.cleanSource self;

  nativeBuildInputs = [ cmake kdePackages.extra-cmake-modules ninja jdk8 file ];
  buildInputs = [ qtbase quazip zlib qtcharts qtwebsockets ]
    ++ lib.optional (lib.versionAtLeast qtbase.version "6") qtwayland
    ++ lib.optional gamemodeSupport gamemode;

  postUnpack = ''
    # Copy tomlplusplus
    rm -rf source/libraries/tomlplusplus
    mkdir source/libraries/tomlplusplus
    cp -a ${tomlplusplus}/* source/libraries/tomlplusplus
    chmod a+r+w source/libraries/tomlplusplus/*
  '';

  dontWrapQtApps = true;

  cmakeFlags = [
    "-GNinja"
    "-DLauncher_QT_VERSION_MAJOR=${lib.versions.major qtbase.version}"
    "-DLauncher_BUILD_PLATFORM=nix"
  ]
  ++ lib.optionals enableLTO [ "-DENABLE_LTO=on" ]
  ++ lib.optionals (msaClientID != "") [ "-DLauncher_MSA_CLIENT_ID=${msaClientID}" ];

  meta = with lib; {
    homepage = "https://github.com/HajDragon/Siftium-Launcher";
    downloadPage = "https://github.com/HajDragon/Siftium-Launcher/releases";
    changelog = "https://github.com/HajDragon/Siftium-Launcher/releases";
    description = "A free, open source launcher for Minecraft";
    longDescription = ''
      Allows you to have multiple, separate instances of Minecraft (each with
      their own mods, texture packs, saves, etc) and helps you manage them and
      their associated options with a simple interface.
    '';
    platforms = platforms.unix;
    license = licenses.gpl3Only;
    maintainers = with maintainers; [ starcraft66 kloenk ];
  };
}
