<!-- Player-facing usage and the source build entry point. -->
# Scalebramble Group Ping

![Scalebramble Group Ping cover](docs/cover.png)

Ping a Vartok Scalebramble or one of its nodules with the Laser Pointer to outline the core and all surviving nodules in that group. The extended outline appears on the installing player's screen.

The Laser Pointer trace passes through Vartok acid shots, keeping the readout on the target behind them.

Subscribe on mod.io or import the release ZIP into MintCat. Equip the Laser Pointer and press Fire to place a normal ping. [mod.io](https://mod.io/g/drg/m/scalebramble-group-ping) · [GitHub releases](https://github.com/LostPatrol/ScalebrambleGroupPing/releases)

Build the ZIP from source with PowerShell 7.4, Unreal Engine 4.27.2 and an installed copy of Deep Rock Galactic. The build uses UAssetAPI for the stock acid projectile's laser trace response. Pass `-StockPak` or `-UAssetApiDll` to specify a local path.

```powershell
./scripts/Build-Pak.ps1 -Version 1.0.1
```

The Pak uses assets and types from a locally installed copy of Deep Rock Galactic. The source tree contains the Blueprint generator and editor declarations. The MIT license applies to this mod's code.
