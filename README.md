<!-- Player-facing usage and the source build entry point. -->
# Scalebramble Group Ping

Ping a Vartok Scalebramble or one of its nodules with the Laser Pointer to outline the core and all surviving nodules in that group. The extended outline appears on the installing player's screen.

The Laser Pointer trace passes through Vartok acid shots, keeping the readout on the target behind them.

Import the release ZIP in MintCat, or use the mod.io listing when available. Equip the Laser Pointer and press Fire to place a normal ping.

Build the ZIP from source with PowerShell 7.4, Unreal Engine 4.27.2 and an installed copy of Deep Rock Galactic. The build uses UAssetAPI for the stock acid projectile's laser trace response. Pass `-StockPak` or `-UAssetApiDll` to specify a local path.

```powershell
./scripts/Build-Pak.ps1 -Version 1.0.1
```

The Pak uses assets and types from a locally installed copy of Deep Rock Galactic. The source tree contains the Blueprint generator and editor declarations. The MIT license applies to this mod's code.
