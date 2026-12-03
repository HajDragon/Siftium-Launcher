# How to import

To import with flakes use

```nix
{
  inputs = {
    siftium.url = "github:HajDragon/Siftium-Launcher";
  };

...

  nixpkgs.overlays = [ inputs.siftium.overlay ]; ## Within configuration.nix
  environment.systemPackages = with pkgs; [ siftium ]; ##
}
```

To import without flakes use channels:

```sh
nix-channel --add https://github.com/HajDragon/Siftium-Launcher/archive/master.tar.gz siftium
nix-channel --update siftium
nix-env -iA siftium
```

or alternatively you can use

```nix
{
  nixpkgs.overlays = [
    (import (builtins.fetchTarball "https://github.com/HajDragon/Siftium-Launcher/archive/develop.tar.gz")).overlay
  ];

  environment.systemPackages = with pkgs; [ siftium ];
}
```
