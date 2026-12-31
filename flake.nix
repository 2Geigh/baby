{
  description = "Development Dependencies for the Baby! CHIP-8 interpreter";

  inputs = {
    nixpkgs.url = "https://channels.nixos.org/nixpkgs-unstable/nixexprs.tar.zst";
    nixpkgs-emscripten.url = "github:NixOS/nixpkgs/a421ac6595024edcfbb1ef950a3712b89161c359";
  };

  outputs = {
    nixpkgs,
    nixpkgs-emscripten,
    ...
  }: let
    systems = ["aarch64-darwin" "x86_64-linux"];
  in {
    devShells = nixpkgs.lib.genAttrs systems (system: let
      pkgs = nixpkgs.legacyPackages.${system};
      emscriptenPkgs = import nixpkgs-emscripten {
        inherit system;
      };
    in {
      default = pkgs.mkShell {
        packages = [
          emscriptenPkgs.emscripten
          pkgs.clang
          pkgs.gdb
          pkgs.pkg-config
          pkgs.pnpm
          pkgs.sdl3
          pkgs.typescript_5
        ];

        shellHook = ''
          echo "Welcome to the development environment of the Baby CHIP-8 interpreter!"
        '';
      };
    });
  };
}
