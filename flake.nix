{
  description = "Development Dependencies for the Baby! CHIP-8 interpretter";

  inputs = {
    nixpkgs.url = "https://channels.nixos.org/nixpkgs-unstable/nixexprs.tar.zst";
  };

  outputs = {nixpkgs, ...}: let
    systems = ["aarch64-darwin" "x86_64-linux"];
  in {
    # nixpkgs.lib.genAttrs -> Define devShells as an attribute set whos attributes are each `system` in `systems`
    devShells = nixpkgs.lib.genAttrs systems (system: {
      default = nixpkgs.legacyPackages.${system}.mkShell {
        packages = with nixpkgs.legacyPackages.${system}; [
          clang
          emscripten
          gdb
          pkg-config
          pnpm
          sdl3 # for native builds only
        ];

        shellHook = ''
          echo "Welcome to the development environment of the Baby CHIP-8 interpretter!"
        '';
      };
    });
  };
}
