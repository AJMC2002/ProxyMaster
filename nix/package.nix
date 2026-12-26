{
  lib,
  stdenv,
  cmake,
  ninja,
  pkg-config,
  wrapGAppsHook3,
  perl,
  xvfb-run,
  boost,
  hunspell,
  hunspellDicts,
  wxwidgets_3_3,
}:
stdenv.mkDerivation {
  pname = "proxymaster";
  version = let
    match = builtins.match ".*project\\(magicseteditor VERSION ([0-9.]+)\\).*" (builtins.readFile ../CMakeLists.txt);
  in
    builtins.head match;

  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../CMakeLists.txt
      ../cmake
      ../COPYING
      ../data
      ../packaging
      ../resource
      ../src
      ../test
    ];
  };

  nativeBuildInputs = [cmake ninja pkg-config wrapGAppsHook3];
  buildInputs = [boost hunspell wxwidgets_3_3];

  doCheck = true;
  nativeCheckInputs = [perl xvfb-run];
  # Even the command line mode needs a display, and the data files in the place where they are for a user
  checkPhase = ''
    runHook preCheck
    export HOME=$(mktemp -d)
    mkdir $HOME/.proxymaster
    ln -s $NIX_BUILD_TOP/$sourceRoot/{data,resource} $HOME/.proxymaster/
    # for the spelling tests
    export XDG_DATA_DIRS=${hunspellDicts.en_US}/share:$XDG_DATA_DIRS
    # validate-locales already fails upstream, because of unused and untranslated strings
    xvfb-run -a ctest --output-on-failure --timeout 60 --exclude-regex validate-locales
    runHook postCheck
  '';

  meta = {
    description = "Design and print your own trading cards and proxies, a fork of Magic Set Editor";
    homepage = "https://github.com/AJMC2002/ProxyMaster";
    license = lib.licenses.gpl2Plus;
    mainProgram = "proxymaster";
    platforms = ["x86_64-linux"];
  };
}
