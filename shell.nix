# shell.nix
let
  pkgs = import <nixpkgs> {};
in
  pkgs.mkShell {
    nativeBuildInputs = with pkgs; [
      gcc
      cmake
      ninja
      pkg-config
      gdb
    ];

    buildInputs = with pkgs; [
      fmt
      tomlplusplus
      mega
      openssl
      libarchive
    ];
  }
