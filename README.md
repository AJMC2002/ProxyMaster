<img src="packaging/linux/icons/hicolor/scalable/apps/proxymaster.svg" width="96" alt="">

# ProxyMaster

[![LinkedIn](https://img.shields.io/badge/LinkedIn-0A66C2?style=flat-square)](https://www.linkedin.com/in/le-moski)
[![Donate](https://img.shields.io/badge/Donate-C2410C?style=flat-square)](https://github.com/AJMC2002/AJMC2002/blob/main/DONATE.md)
[![More projects](https://img.shields.io/badge/More_projects-333?style=flat-square&logo=github)](https://github.com/AJMC2002?tab=repositories)
[![License](https://img.shields.io/badge/License-GPL--2.0--or--later-555?style=flat-square)](COPYING)

Design your own trading cards and proxies, and print them at the right size. ProxyMaster runs natively on Linux.

It is a fork of [Magic Set Editor 2](https://github.com/G-e-n-e-v-e-n-s-i-S/MagicSetEditor2) (MSE), and opens and saves the same `.mse-set` files. Compared to MSE it adds:

 * A Nix flake, a portable Linux release, and desktop files and icons
 * Fixed printing on Linux: no blank first page, no missing last page
 * Fixed symbol editor: subtract, intersect and difference work on Linux
 * Pick a game at the first start, and its card frames, fonts and spelling dictionary are downloaded for you
 * Look up Magic cards by name or from a decklist, with their text, art and matching card frame
 * Add tokens and emblems: a blank one, one you search for, or all the ones that your cards make
 * Pick mana symbols from a window with pictures, and drop or paste art right on the card
 * Cut, stretch or fit a picture to the card, and use your own picture, your own drawing or the icon of a Magic set as set icon, with another one for each rarity if you want
 * Make your own card backs, with your own text and pictures on the Magic back or a picture of your own, and print them on the other side of the cards
 * Templates made on Windows also work when they mix up upper and lower case in file names
 * All downloaded fonts work, instead of only the first one
 * Templates can be installed from inside the program on Linux
 * Fixes for a freeze after installing templates, and for windows and number boxes that were too small

## Install

### NixOS and Nix

Try it without installing:

```bash
nix run github:AJMC2002/ProxyMaster
```

Or add it to a flake based configuration:

```nix
# flake.nix
inputs.proxymaster = {
  url = "github:AJMC2002/ProxyMaster";
  inputs.nixpkgs.follows = "nixpkgs";
};

# in a module that gets `inputs` through specialArgs
environment.systemPackages = [
  inputs.proxymaster.packages.${pkgs.stdenv.hostPlatform.system}.default
];
```

### Other distributions

Download the `linux-x86_64.tar.gz` file from the [latest release](https://github.com/AJMC2002/ProxyMaster/releases/latest), extract it, and run `bin/proxymaster`. To add it to your application menu, run `./install.sh`.

It needs glibc 2.36 or newer (Debian 12, Ubuntu 24.04, Fedora 37, or newer), GTK 3 and libcurl.

## Getting started

 1. The first time, ProxyMaster asks which game you want to make cards for. Select one and press **Download** to get it with a few card frames and the fonts that belong on the cards. There is Magic, Pokémon, Yu-Gi-Oh!, Digimon, Cardfight!! Vanguard, Force of Will, World of Warcraft, Legend of the Five Rings, Star Wars, VS System, Munchkin and Wingspan. More games can be added later.
 2. Most games have more card frames, for Magic there are hundreds, such as showcase, borderless and retro ones. They are in **Manage downloads** in the first window (or **File > Manage Downloads**), in groups below the game. Click on one to see what it looks like. You can download, update or uninstall a whole game, a group, or a single card frame. **Open Folder** shows the files.
 3. Create a new set and add your cards. To start from existing Magic cards, choose **Cards > Look Up Cards and Tokens**. Type a part of the name to see the card and choose a printing, or paste a decklist or CSV from Moxfield, Archidekt, MTG Arena, MTGO and most other sites. You can change everything on the cards afterwards. **Cards > Add Token** adds a blank token, and **Cards > Add Tokens This Card Makes** finds the tokens and emblems of the selected cards.
 4. Use **File > Print** to print them, or **File > Export** to save images.

When you add more Magic card frames, the fonts that they use are downloaded as well.

The frames and fonts are made by the [MSE community](https://github.com/MagicSetEditorPacks) and are not part of ProxyMaster. They are placed in `~/.proxymaster`.

Cards are looked up on [Scryfall](https://scryfall.com), which is not affiliated with ProxyMaster. The text and art of the cards belong to Wizards of the Coast and the artists.

When printing, turn off scaling ("fit to page") in the print dialog, otherwise the cards get the wrong size. **Print Test Page** prints a ruler and the outline of a card to check this.

If you used MSE on Linux before, copy your templates and settings with `mkdir -p ~/.proxymaster && cp -r ~/.magicseteditor/. ~/.proxymaster/`.

The [wiki](https://github.com/AJMC2002/ProxyMaster/wiki) explains everything in more detail. To make your own templates, see the [documentation of MSE](https://mseverse.miraheze.org/wiki/Category:MSE_Documentation).

## License

GNU General Public License 2 or later, like Magic Set Editor itself, see [COPYING](COPYING). Magic Set Editor was made by Twan van Laarhoven and [many others](https://github.com/AJMC2002/ProxyMaster/graphs/contributors).

ProxyMaster is not affiliated with or endorsed by Wizards of the Coast. Proxies are for personal use, don't sell them or pass them off as real cards.

## Dependencies

The code depends on
 * wxWidgets >= 3.3.3, on Linux built with `wxUSE_PRIVATE_FONTS` (off by default), otherwise downloaded fonts are not used
 * boost
 * hunspell


## Building on Windows with Visual Studio

On windows, the program can be compiled with Visual Studio (recommended) or with mingw-gcc.
 * Visual Studio instructions up-to-date as of April 2024
 * Download and install [Visual Studio Community Edition](https://visualstudio.microsoft.com/vs/community/)
 * Download and install [vcpkg](https://github.com/microsoft/vcpkg)
 * Use vcpkg to install pkgconf, wxwidgets, boost, hunspell:

````
.\vcpkg install pkgconf wxwidgets[fonts] boost-smart-ptr boost-regex boost-logic boost-pool boost-iterator boost-json hunspell --triplet=x64-windows-static
````
and/or
````
.\vcpkg install pkgconf wxwidgets[fonts] boost-smart-ptr boost-regex boost-logic boost-pool boost-iterator boost-json hunspell --triplet=x86-windows-static
````
(these two lines differ only by the triplet at the end. Use x64 for 64 bit operating systems, and x86 for 32 bit.)

then, regardless of your choice
````
.\vcpkg integrate install
````

 * Inside Visual Studio go to File menu > Open > Folder... > select the Magic Set Editor source code root folder.
 * Select the configuration that you want to build (probably release x64-windows-static). Make sure you have installed all the packages with the corresponding triplet.

![configuration](https://github.com/G-e-n-e-v-e-n-s-i-S/MagicSetEditor2/blob/main/resource/readme/configuration.png)

 * Just to the right of that, select magicseteditor.exe. (These options sometimes get de-selected. If you suddenly can't build anymore, make sure to re-select these.)
 * To build the app go to Build menu > build magicseteditor.exe

Notes:
 * You will most likely get a message about being unable to open hunspell-1.7.lib because pkgconf forgets to add the actual path to HUNSPELL_LIBRARIES. If so, uncomment the noted line in CMakeLists.txt (line 31) and point it to the root vcpkg installation to find the correct hunspell-1.7.lib file.

![hunspell](https://github.com/G-e-n-e-v-e-n-s-i-S/MagicSetEditor2/blob/main/resource/readme/hunspell.png)

 * For running tests you will also need to download and install perl (For example [Strawberry perl](http://strawberryperl.com/) or using [MSYS2](https://www.msys2.org/)). The tests can be run from inside visual studio


## Building on Windows with GCC (MSYS2)

 * Download and install [msys2](https://www.msys2.org/)
 * Install a recent version of the gcc compiler, cmake, and wxWidgets libraries:

```
pacman -S mingw32/mingw-w64-i686-gcc
pacman -S mingw32/mingw-w64-i686-wxWidgets
pacman -S mingw32/mingw-w64-i686-boost
pacman -S mingw32/mingw-w64-i686-hunspell
pacman -S cmake
```

   Use `mingw64/mingw-w64-x86_64-...` instead of for the 64bit build.
 * Build

```
cmake -G "MSYS Makefiles" -H. -Bbuild -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

 Use `CMAKE_BUILD_TYPE=Debug` for a debug build.


## Building on Linux / FreeBSD

With Nix, `nix build` builds the program and runs the tests, and `nix develop` opens a shell with everything that is needed to build it by hand.

Otherwise install wxWidgets 3.3.3 or newer (most distributions only have 3.2), Boost, Hunspell, CMake and a C++17 compiler, then:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

To make the portable release with Docker:

```
docker build --platform=linux/amd64 -f packaging/linux/portable/Dockerfile --output type=local,dest=dist .
```

### Checking the code

`nix develop` also has clang-tidy and clang-format. Use them through the build folder:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target lint
cmake --build build --target format
```

 * `lint` checks all code with clang-tidy, which takes a few minutes. The checks are in `.clang-tidy`. Set `-DLINT_JOBS=` to use more or fewer processes, each needs up to 1 GB of memory.
 * `format` formats the lines you changed since the last commit with clang-format, and `format-check` only shows what it would change. To compare with a branch instead, use `-DFORMAT_BASE=main`. Don't format whole files, that makes it hard to merge changes from upstream.
 * `nix flake check` builds the program, runs the tests and runs the lint.

## Building on Mac OS

 * Install the dependencies; for example, using Homebrew: (Note: Tested with boost 1.92.0, wxmac (wxwidgets) 3.3.3, hunspell 1.7.3, cmake 4.4.2, dylibbundler 1.0.5.)

```
brew install boost wxwidgets hunspell cmake dylibbundler pkg-config
```

 * Then use cmake to build:

```
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_APPLE_BUNDLE=1 ..
cmake --build .
```

 Use `CMAKE_BUILD_TYPE=Debug` for a debug build.
 * Finally, run the application bundle:

```
open ./magicseteditor.app
```

### Installing resources
When you launch the app, it should tell you where to put your templates. Typically that's `$HOME/Library/Application Support/magicseteditor` (copy the `data/` folder there).

### Autoupdater support
The auto-updater isn't working on macOS just yet, so you'll have to continue sourcing app and template updates the old-fashioned way.
