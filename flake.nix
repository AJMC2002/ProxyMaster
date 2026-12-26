{
  description = "Magic Set Editor, a trading card designer, packaged natively for Linux";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = {
    self,
    nixpkgs,
  }: let
    system = "x86_64-linux";
    pkgs = nixpkgs.legacyPackages.${system};
    magicseteditor = pkgs.callPackage ./nix/package.nix {};
  in {
    packages.${system} = {
      inherit magicseteditor;
      default = magicseteditor;
    };

    apps.${system}.default = {
      type = "app";
      program = pkgs.lib.getExe magicseteditor;
      meta.description = magicseteditor.meta.description;
    };

    # Building the package also runs the test suite.
    checks.${system}.default = magicseteditor;

    devShells.${system}.default = pkgs.mkShell {
      inputsFrom = [magicseteditor];
      packages = [pkgs.ccache pkgs.gdb];
    };

    formatter.${system} = pkgs.alejandra;
  };
}
