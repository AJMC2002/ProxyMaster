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
  wxwidgets_3_3,
}:
stdenv.mkDerivation {
  pname = "magicseteditor";
  version = let
    match = builtins.match ".*project\\(magicseteditor VERSION ([0-9.]+)\\).*" (builtins.readFile ../CMakeLists.txt);
  in
    builtins.head match;

  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../CMakeLists.txt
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
  # Even the command line mode needs a display and a home directory
  checkPhase = ''
    runHook preCheck
    # validate-locales already fails upstream, because of unused and untranslated strings
    HOME=$(mktemp -d) xvfb-run -a ctest --output-on-failure --exclude-regex validate-locales
    runHook postCheck
  '';

  meta = {
    description = "Design your own trading cards";
    homepage = "https://github.com/AJMC2002/MagicSetEditor2";
    license = lib.licenses.gpl2Plus;
    mainProgram = "magicseteditor";
    platforms = ["x86_64-linux"];
  };
}
