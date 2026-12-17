# Jelenetadatbázis — formátum

A Half-Life 2-ben nincsenek klasszikus, irányítást elvevő cutscene-ek;
szkriptelt jelenetek vannak (choreographed scenes), amelyek alatt a
játékos többnyire mozoghat és nézhet körbe, miközben Alyx és mások
beszélnek és cselekszenek. Az AccessMod ezeket külön jelzi:

- Jelenet indulásakor: „Jelenet kezdődik: <cím>. <mi történik>
  Beszél: <ki>. <párbeszéd összefoglalása> <mit tegyen a játékos>"
- Jelenet közben: a beszélő bemondása váltáskor („Alyx beszél.").
- Jelenet végén: „Jelenet vége. Új feladat: <következő feladat>"
- Jelenet alatt az automatikus odavezetés és a lépésváltás szünetel.
- **J** billentyű (`accessmod_scene_repeat`): az aktuális vagy legutóbbi
  jelenetleírás megismétlése.

Az adatbázis kampányonként tagolódik, pályánként egy fájllal, ugyanúgy,
mint a küldetésútmutató:

```
resource/accessmod/scenes/
  hl2/<pályanév>.txt    Half-Life 2      (előtag: d1_ / d2_ / d3_)
  ep1/<pályanév>.txt    Episode One      (előtag: ep1_)
  ep2/<pályanév>.txt    Episode Two      (előtag: ep2_)
```

Annotálási sorrend: a történet elejétől haladunk, vagyis a Half-Life 2
kampánya az első (`d1_trainstation_01`-től), az Episode One és Episode
Two adatbázisa később bővül.

## Jelenetmezők

Minden `"scene" { ... }` blokk egy átvezető jelenet:

| Mező | Jelentés |
|---|---|
| `id` | Egyedi azonosító, naplózáshoz (pl. `trainstation01_gman_intro`). |
| `title` | Rövid cím, ezt mondja be először a mod. |
| `description` | Mi történik a jelenetben, magyarul: ki van jelen, hol, mit csinál. |
| `speakers` | Ki(k) beszélnek, pl. `G-Man` vagy `Alyx és Dog`. |
| `dialogue` | A párbeszéd összefoglalása, fontos sorok magyarul. Nem a játék feliratszövege, hanem saját összefoglalás. |
| `player_action` | Mit tegyen a játékos közben: maradj egy helyben, nézz valamerre, kövesd valakit, stb. |
| `after` | Mi a feladat a jelenet után. Ha üres, a mod az aktuális küldetéslépést mondja be. |
| `duration_hint` | Kb. meddig tart, pl. `kb. fél percig`. |
| `match_entity` | A jelenetentitás neve a pályán (pontos illesztés, az entitásnaplóból). |
| `match_scene_file` | A koreografiafájl (.vcd) pontos útvonala (pontos illesztés). |
| `match_scene_contains` | A koreografiafájl útvonalának részlete (részleges illesztés, amíg a pontos név nem ismert). |
| `major` | `"1"`, ha fontos, bemondandó jelenet. `"0"` esetén a mod csak naplózza. |

Illesztési sorrend: `match_entity`, majd `match_scene_file`, végül
`match_scene_contains`. Legalább az egyik illesztőmező kell, különben a
jelenet soha nem fog bemondódni.

## Működés és szűrés

- A szerveroldal a `logic_choreographed_scene` / `scripted_scene`
  entitások indulását, végét és beszédsorait küldi a kliensnek; a kliens
  illeszt az adatbázishoz, és dönt a bemondásról.
- NPC egysoros válaszok (`instanced_scripted_scene`) és idle/background
  koreografiák soha nem mondódnak be jelenetként, csak naplózódnak.
- `accessmod_scene_announce`: 0 = ki, 1 = csak adatbázisban ismert,
  fontos jelenetek (alap), 2 = minden jelenet (annotációhoz, debug).
- `accessmod_scene_narration`: jelenetleírás bemondása a jelenet elején.
- `accessmod_scene_speakers`: beszélő bemondása váltáskor.
- `accessmod_scene_pause_guidance`: odavezetés/lépésváltás szüneteltetése
  jelenet alatt.
- `accessmod_scene_test`: tesztbemondás valódi jelenet nélkül.

A feliratszöveg szó szerinti bemondása későbbi mérföldkő: a beszédsor
hangtokenje már most naplózódik (`accessmod_client.log`), ebből és a
játék saját feliratfájljából (futásidőben beolvasva, nem szállítva)
készül majd a feliratbemondás.

## Annotálás

Az entitásnevek és koreografiafájlok forrása a játékban futtatott mod
naplója: minden jelenetesemény bekerül az `accessmod_client.log` és
`accessmod_server.log` fájlba (entitásnév, .vcd fájl, beszélő,
hangtoken), az `accessmod_dump_entities` pedig a pálya entitásait
listázza. Ismeretlen értéket nem találunk ki: amíg nincs napló, a minta
részleges illesztéssel (`match_scene_contains`) működik, és a fájl
elején őszintén jelölve van, hogy játékbeli igazolásra vár.
