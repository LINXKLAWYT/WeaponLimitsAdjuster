# Weapon Limits Adjuster 2.0

*[English](README.md)*

**[Descargar](../../releases/latest)** · [Todos mis mods de GTA V](https://linxklawyt.github.io/klaw-gta-mods/)

Sube dos límites de GTA V Legacy que cierran el juego cuando hay muchas armas añadidas: archivos `weapons.meta` (de 160 a 512) y componentes de armas (de 470 a 1024). Reescrito a partir de [gtav-WeaponLimitsAdjuster](https://github.com/alexguirre/gtav-WeaponLimitsAdjuster).

## Instalación

1. Necesitas un cargador ASI: `dinput8.dll`, que viene con [ScriptHookV](https://www.dev-c.com/gtav/scripthookv/).
2. Cierra el juego y quita cualquier otro mod que cambie lo mismo.
3. Copia `WeaponLimitsAdjuster.asi` y `WeaponLimitsAdjuster.ini` del ZIP junto a `GTA5.exe`.
4. Entra en el modo historia, con BattlEye desactivado. `WeaponLimitsAdjuster.log`, en la misma carpeta, debe tener una línea como esta:

```
Components: OK, 470 -> 1024 (20 references)
```

## Ajustes

Los dos límites están en `WeaponLimitsAdjuster.ini`. Cada archivo `weaponcomponents.meta` sigue pudiendo tener 470 componentes como mucho.

## Cambios respecto al original

- Encuentra todos los usos de la lista y los comprueba antes de cambiarlos. El original iba uno a uno y podía dejar el juego a medias.
- Espera si el juego todavía está cifrado en memoria.
- El `.ini` del original también sirve.

## Estado

Funciona en el juego con la versión **1.0.3889.0** de GTA V Legacy. Solo para el modo historia: no funciona en GTA Online. Si algo no encaja (otra versión del juego, o un mod parecido ya instalado), no cambia nada y escribe el motivo en el registro.

## Compilar

Con [Zig](https://ziglang.org/download/):

```
.\build.ps1 -Zig <zig.exe>
```

`test` necesita una copia de la memoria de GTA5.exe, que no se incluye.

## Hecho con IA

El código está escrito con una IA (Claude). La idea, las decisiones y las pruebas en el juego son de Klaw.

## Créditos y licencia

Basado en el trabajo de alexguirre. MIT: mira `LICENSE.txt`. No usa el código que el original tomó de FiveM.
