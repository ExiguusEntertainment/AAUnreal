# Paladin first quest resources

Read-only source audit of L30, L301, L531, L31, and L22. Coordinates below are original map coordinates, not Unreal world coordinates. A source placement is not proof that the automation route can reach it.

## Runtime verification status

The main Paladin route has verified pickup of L31 Thing 36 Greater Healing and Things 10, 32, and 34 Reduce Poison, L22 Thing 93 Cure Poison, and L22 Thing 91 Greater Healing. The latest route retained a Greater Healing dose after defeating Jugurtha. Other entries below are source placements unless separately recorded in the route evidence.

## Effects and permissions

Native inventory rules come from `Resources/ArtFinal/INVDESC/DESxxxxx.TXT`; object values come from native object INF records. These supplies have no explicit class restriction and are usable by Paladin.

| Type | Effect in raw game units | Duration | Native value, copper |
|---|---|---|---:|
| 354 | Restore 1000 HP | Immediate | 150 |
| 800 | Restore 1000 HP | Immediate | 150 |
| 801 | Restore 2500 HP | Immediate | 300 |
| 802 | Restore 5000 HP | Immediate | Not audited |
| 803 | Health regeneration modifier +300; costs 200 food and water | 3000 ticks, about 42.9 seconds | 400 |
| 806 | Halve poison, rounding remaining poison upward | Immediate | 150 |
| 807 | Clear poison | Immediate | 600 |
| 809 | Shield +15 | 10000 ticks, about 142.9 seconds | 300 |
| 814 | Speed +15 | 5000 ticks, about 71.4 seconds | 200 |
| 368 | Speed +25 | 8000 ticks, about 114.3 seconds | 500 |

Durations use 70 ticks per second. Regeneration +300 adds roughly 37 raw HP per six-second needs tick at full food; food scales recovery. It is a modest supplement rather than a strong poison remedy. Displayed health uses a different scale: the original description labels scroll 354 as +10.

No placed item in these five maps grants poison resistance, invulnerability, or invisibility. Scroll 352 grants Resist Poison but is absent. The monster types present cannot drop these defenses under the current source-derived ordinary treasure table. Jugurtha drops ring 415 (Shield +5 while worn) and mace 234 (Electricity Attack while readied). Neither grants poison resistance. Armor and shielding reduce direct injury, but poison accumulation is calculated before armor and periodic poison injury bypasses armor.

## Original placements

| Map | Thing | Type | Original coordinates |
|---|---:|---:|---|
| L30 | 5, 298, 299 | 801 | (1532, 1482), (1632, 1482), (1736, 1480) |
| L30 | 220, 221 | 800 | (3220, 3142), (3344, 3254) |
| L30 | 301, 303 | 802 | (2982, 1190), (3004, 1190) |
| L30 | 232, 304 | 809 | (3296, 3220), (3008, 1160) |
| L30 | 372, 373 | 800 | (-1204, 2826), (-956, 2292) |
| L30 | 451, 452 | 800 | (294, 1889), (294, 1866) |
| L301 | 295, 296, 297 | 800 | (536, 868), (-680, 880), (1912, -296) |
| L531 | 87, 88 | 800 | (-1008, 388), (2664, 1664) |
| L31 | 10 | 806 | (2888, 152) |
| L31 | 32, 34 | 806 | (3042, -241), (3004, -240) |
| L31 | 33 | 809 | (2796, 174) |
| L31 | 35 | 814 | (3052, -212) |
| L31 | 36 | 801 | (2848, 160) |
| L31 | 37 | 368 | (2930, -230) |
| L31 | 215 | 354 | (2062, -322) |
| L22 | 81, 83 | 806 | (104, -206), (-1118, 159) |
| L22 | 84 | 814 | (-1122, -320) |
| L22 | 85 | 803 | (-1792, 128) |
| L22 | 86 | 801 | (-1450, -78) |
| L22 | 87, 88 | 800 | (-1792, 176), (-1904, 2268) |
| L22 | 89, 90 | 800 | (-1404, 2201), (-1378, 2201) |
| L22 | 91 | 801 | (-1212, 1970) |
| L22 | 92, 93 | 807 | (-1904, 2242), (-1604, 2064) |

## Armor placements

Paladin can equip plate under the source proficiency checks. The following pieces have armor value 20. Source placement does not establish route accessibility.

| Map | Thing | Type | Piece | Original coordinates |
|---|---:|---:|---|---|
| L301 | 274 | 708 | Iron Plate Helmet | (376, 3686) |
| L301 | 275 | 709 | Iron Plate Breast Plate | (404, 3648) |
| L301 | 276, 277 | 710 | Two Iron Plate Gauntlets | (394, 3713), (374, 3721) |
| L301 | 278 | 711 | Iron Plate Leggings | (424, 3714) |
| L22 | 34 | 708 | Iron Plate Helmet | (80, -232) |
| L22 | 35 | 711 | Iron Plate Leggings | (-1388, 2120) |

Native values: helmet 1200 copper, breast plate 4800, each gauntlet 800, leggings 2400.

## Source references

Original maps and objects: `Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/*.MAP` and `Resources/ArtFinal/INVDESC`, `OBJDESC2`, and `OBJS` beneath the same external game tree. Runtime interpretation: `NativeWadItemSource.cpp`, `NativeWadInventory.cpp`, `NativeWadPlayer.cpp`, `NativeWadRules.h`, and `NativeWadEncounter.h`.

This audit did not modify gameplay, run builds, or launch the game.
