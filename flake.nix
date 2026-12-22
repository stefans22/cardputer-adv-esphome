{
  description = "M5Stack Cardputer-Adv as a remote for Home Assistant and Music Assistant (ESPHome)";

  # nixos-unstable for a current ESPHome; keep the version close to the
  # ESPHome Device Builder in Home Assistant (see docs/setup.md).
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" "aarch64-darwin" "x86_64-darwin" ];
      forAll = f: nixpkgs.lib.genAttrs systems (s: f nixpkgs.legacyPackages.${s});
    in {
      devShells = forAll (pkgs: {
        default = pkgs.mkShell {
          packages = with pkgs; [ esphome yamllint gcc (python3.withPackages (p: [ p.jinja2 p.pyyaml p.pillow p.freetype-py ])) ];
          shellHook = ''echo "ESPHome $(esphome version 2>/dev/null | cut -d' ' -f2) – ./scripts/check.sh runs all checks"'';
        };
      });
    };
}
