# Küldetéslépés-adatbázis — formátum

Az egyesített Steam-kiadásban egyetlen játékból választható a
Half-Life 2, az Episode One és az Episode Two; az AccessMod egyetlen
modként szolgálja ki mindhárom kampányt. Az adatbázis ezért kampányonként
tagolódik, pályánként egy fájllal:

```
resource/accessmod/missions/
  hl2/<pályanév>.txt    Half-Life 2      (előtag: d1_ / d2_ / d3_)
  ep1/<pályanév>.txt    Episode One      (előtag: ep1_)
  ep2/<pályanév>.txt    Episode Two      (előtag: ep2_)
```

Példa: `missions/ep1/ep1_citadel_00.txt`. A mod a kampányt a pályanév
előtagjából ismeri fel, pályabetöltéskor a megfelelő kampánymappából
olvassa be a fájlt, és a lépéseket sorban bemondja magyarul. (Régi,
kampány nélküli elhelyezést a betöltő visszafelé kompatibilitásból még
elfogad, de új fájl mindig a kampánymappába kerül.)

## Lépésmezők

Minden `"step" { ... }` blokk egy feladat:

| Mező | Jelentés |
|---|---|
| `id` | Egyedi azonosító, naplózáshoz (pl. `citadel00_kovess_alyxot`). |
| `title` | Rövid cím, ezt mondja be először a mod. |
| `instruction` | Mi a feladat, merre kell haladni, mit kell csinálni, mi történik utána. |
| `hint1` | 1. segítségszint: általános cél. |
| `hint2` | 2. segítségszint: konkrét irány vagy művelet. |
| `hint3` | 3. segítségszint: lépésről lépésre. |
| `action` | `wait`, `follow`, `goto`, `use`, `combat`, `puzzle`. Az automatikus odavezetés célpontja ehhez a lépéshez kapcsolódik. |
| `target_class` | A cél entitásosztálya (pl. `npc_alyx`, `weapon_physcannon`). |
| `target_name` | A cél entitásneve, ha van (az entitásnaplóból). |
| `target_pos` | Célkoordináta `"x y z"` formában. Ha meg van adva, a lépés automatikusan teljesül, amikor a játékos `radius` távolságon belülre ér. |
| `radius` | Teljesülési sugár Source-egységben (alapértelmezés: 128). |
| `combat` | `"1"`, ha ebben a szakaszban harc következik. A mod előre figyelmeztet, és elmondja, milyen harcsegítség érhető el. |

## Működés

- **F7** (`accessmod_objective`): aktuális feladat és instrukció megismétlése.
- **F8** (`accessmod_hint`): fokozatos segítség; minden nyomás részletesebb
  szintet mond (általános cél → konkrét irány/művelet → lépésről lépésre).
- **F12** (`accessmod_objective_next`): kézi lépésváltás előre;
  `accessmod_objective_prev` visszafelé.
- Automatikus lépésváltás: ha a lépéshez `target_pos` tartozik, közelség
  alapján. Későbbi mérföldkőben trigger- és entitásállapot-alapú
  teljesülés is lesz.
- Lépésváltáskor a mod automatikusan bemondja az új feladatot.
- A korábbi instrukciók az üzenettörténetből visszanézhetők:
  **F10/F11** (`accessmod_history_prev` / `accessmod_history_next`).
- Az automatikus odavezetés (későbbi mérföldkő) célpontja mindig az
  aktuális lépés `target_class` / `target_name` / `target_pos` értéke,
  így az instrukció és az odavezetés együtt működik.

## Annotálás

A koordináták és entitásnevek forrása a játékban futtatott
`accessmod_dump_entities` parancs naplója (`accessmod_entities.log` a mod
mappájában): osztály, név, pozíció. Ismeretlen értéket nem találunk ki;
amíg nincs napló, a lépés koordináta nélkül, kézi váltással működik.
