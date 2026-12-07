<!-- Player-facing usage and the source build entry point. -->
# Scalebramble Group Ping

Ping a Vartok Scalebramble or one of its nodules with the Laser Pointer to outline the core and all surviving nodules in that group. The extended outline appears on the installing player's screen.

Import the release ZIP in MintCat, or use the mod.io listing when available. Equip the Laser Pointer and press Fire to place a normal ping.

Build the ZIP from source with PowerShell 7.4 and Unreal Engine 4.27.2.

```powershell
./scripts/Build-Pak.ps1 -Version 1.0.0
```

The Pak uses assets and types from a locally installed copy of Deep Rock Galactic. The source tree contains the Blueprint generator and editor declarations. The MIT license applies to this mod's code.
