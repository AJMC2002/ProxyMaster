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

    # Building the package also runs the test suite.
    checks.${system}.default = proxymaster;

    devShells.${system}.default = pkgs.mkShell {
      inputsFrom = [proxymaster];
      packages = [pkgs.ccache pkgs.gdb];
    };

    formatter.${system} = pkgs.alejandra;
  };
}
