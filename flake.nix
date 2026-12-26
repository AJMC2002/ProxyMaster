{
  description = "ProxyMaster, a designer for trading cards and proxies (fork of Magic Set Editor)";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = {
    self,
    nixpkgs,
  }: let
    system = "x86_64-linux";
    pkgs = nixpkgs.legacyPackages.${system};
    proxymaster = pkgs.callPackage ./nix/package.nix {};
  in {
    packages.${system} = {
      inherit proxymaster;
      default = proxymaster;
    };

    apps.${system}.default = {
      type = "app";
      program = pkgs.lib.getExe proxymaster;
      meta.description = proxymaster.meta.description;
    };

    checks.${system} = {
      # Building the package also runs the test suite.
      default = proxymaster;
      lint = pkgs.callPackage ./nix/lint.nix {inherit proxymaster;};
    };

    devShells.${system}.default = pkgs.mkShell {
      inputsFrom = [proxymaster];
      # clang-tools has clang-tidy and clang-format, for the lint and format targets
      packages = [pkgs.ccache pkgs.gdb pkgs.clang-tools];
    };

    formatter.${system} = pkgs.alejandra;
  };
}
