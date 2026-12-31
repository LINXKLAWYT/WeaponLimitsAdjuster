# Weapon Limits Adjuster 2.0

*[Español](README.es.md)*

**[Download](../../releases/latest)** · [All my GTA V mods](https://linxklawyt.github.io/klaw-gta-mods/)

Raises two limits of GTA V Legacy that crash the game when there are many added weapons: `weapons.meta` files (160 to 512) and weapon components (470 to 1024). Rewritten from [gtav-WeaponLimitsAdjuster](https://github.com/alexguirre/gtav-WeaponLimitsAdjuster).

## Installation

1. You need an ASI loader: `dinput8.dll`, which comes with [ScriptHookV](https://www.dev-c.com/gtav/scripthookv/).
2. Close the game and remove any other mod that changes the same thing.
3. Copy `WeaponLimitsAdjuster.asi` and `WeaponLimitsAdjuster.ini` from the ZIP next to `GTA5.exe`.
4. Start the story mode, with BattlEye off. `WeaponLimitsAdjuster.log`, in the same folder, must have a line like this:

```
Components: OK, 470 -> 1024 (20 references)
```

## Settings

Both limits are in `WeaponLimitsAdjuster.ini`. Each single `weaponcomponents.meta` can still have 470 components at most.

## Changes from the original

- It finds every use of the list and checks them all before changing them. The original went one by one, and could leave the game half changed.
- It waits if the game is still encrypted in memory.
- The `.ini` of the original also works.

## Status

Works in the game with build **1.0.3889.0** of GTA V Legacy. Story mode only: it does not work in GTA Online. If something does not match (another version of the game, or a similar mod already installed), it changes nothing and writes the reason in the log.

## Build

With [Zig](https://ziglang.org/download/):

```
.\build.ps1 -Zig <zig.exe>
```

`test` needs a copy of the memory of GTA5.exe, which is not included.

## Made with AI

The code was written with an AI (Claude). The idea, the decisions and the tests in the game are by Klaw.

## Credits and licence

Based on the work of alexguirre. MIT: see `LICENSE.txt`. The code that the original took from FiveM is not used.
