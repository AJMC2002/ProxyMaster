# Checks all code with clang-tidy, see .clang-tidy
{
  lib,
  proxymaster,
  clang-tools,
}:
proxymaster.overrideAttrs (old: {
  pname = "proxymaster-lint";

  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../.clang-tidy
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

  nativeBuildInputs = old.nativeBuildInputs ++ [clang-tools];

  # clang-tidy reads the code itself, so there is nothing to compile first
  cmakeFlags = ["-GNinja" "-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON"];
  buildPhase = ''
    runHook preBuild
    cmake -DLINT_JOBS=$NIX_BUILD_CORES . > /dev/null
    ninja lint
    runHook postBuild
  '';
  doCheck = false;
  installPhase = "touch $out";
  dontFixup = true;
})
