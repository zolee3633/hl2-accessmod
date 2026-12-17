# Half-Life 2 — AccessMod megvalósítási terv (egyesített Steam-kiadás)

*GTA Access-stílusú akadálymentesítő mod: képernyőolvasós beszéd, objektumszkenner,
automatikus odavezetés, menüfelolvasás.*

Készült: 2026-12-16, frissítve az egyesített Steam-kiadásra (a felhasználó
pontosítása: egyetlen játékból választható a Half-Life 2, az Episode One
és az Episode Two, és az egészet erre kell megtervezni). A felhasználó
döntése alapján az annotálás a történet elejével indul: előbb a
Half-Life 2 kampánya készül pályáról pályára, utána az Episode One,
végül az Episode Two. Állapot: a felhasználó jóváhagyta a
megvalósítást; a 0. mérföldkő forráscsomagja 0.8.0 verzióban elkészült
(egy mod három kampányra, bemondott játékválasztó menü váza,
kampányonkénti küldetés- és jelenetadatbázis, átvezető jelenetek
jelzése, telepítő szkript, CI workflow), Windows-build és játékbeli
teszt még nem történt. Részletek a 17. pontban.

## 1. Cél és prioritások

A felhasználó prioritásai, sorrendben:

1. **Automatikus odavezetés** — a mod vezesse el a játékost a következő célhoz,
   Alyxhoz vagy ajtóhoz, elakadáskezeléssel.
2. **Objektumok bemondása** — szkenner ellenségekre, Alyxra, ajtókra, kapcsolókra,
   felvehető tárgyakra és veszélyekre: név, távolság, irány, magyarul,
   képernyőolvasóval.
3. **A játék menüjének felolvasása.**
4. **Küldetésútmutató magyar instrukciókkal** (felhasználói követelmény,
   lásd 8. és 17.1 pont): pályánkénti lépésadatbázis, feladatismétlés,
   fokozatos hintszintek, automatikus lépésváltás, üzenettörténet;
   az odavezetés célpontjai ehhez kapcsolódnak.
5. **Akadálymentes Windows-telepítő + hordozható zip** (17.2 pont).
6. **Automatikus tűzharc és adaptív segítség** (17.3 pont), kapcsolhatóan
   és fokozatokban, soha nem kényszerítve.
7. **Átvezető jelenetek külön jelzése** (felhasználói követelmény,
   17.5 pont): jelenet kezdete/vége bemondása, ki beszél és mi történik
   narrációja, beszélőváltás jelzése, odavezetés szüneteltetése jelenet
   alatt, jelenetleírás ismétlése J billentyűvel.
8. **Célpont-rögzítés billentyűparanccsal** (felhasználói követelmény,
   17.7 pont): T rögzít és léptet, Shift+T előző célpont, U elengedés,
   K harcsegítség-fokozat; bemondott név/távolság/irány/életerő,
   találat-, ölés- és célpontvesztés-bemondás.
9. Később: feliratszöveg szó szerinti bemondása.

A minta a GTA Access (GTA V): NVDA-val olvassa a menüket, feliratokat és
küldetésutasításokat, szkennerrel keres személyeket, járműveket, ajtókat és
helyeket távolság- és iránybemondással, autopilótával odavezet a célhoz, harcban
célra rögzít, és küldetéslépésekben is segít.
([GTA Access](https://madnessinnsmouth.com/gta-access/))

### Adottságok

- A felhasználó **Windowson NVDA-t használ magyar hanggal** — a beszéd tehát
  NVDA-n keresztül, magyar bemondásokkal készül, SAPI csak tartalék.
- A felhasználónak **Steam-verziója van** az egyesített Half-Life 2
  kiadásból: egyetlen játékból választható a Half-Life 2, az Episode One
  és az Episode Two. A terv és a mod ezért egyetlen modként, három
  kampányra készül — nem Episode One-specifikusan.
- Nekünk (fejlesztői oldal) **nincs HL2 licencünk és nincs Windowsos
  tesztgépünk GPU-val**: a játékot nem tudjuk helyben futtatni és kipróbálni.
  Minden mérföldkő a felhasználó Windowsos tesztelésével zárul (lásd 10. pont).
  Ez a projekt legfontosabb korlátja, a terv minden lépése erre épít.

## 2. A játék és az SDK jelenlegi állapota

### 2.1 Egyesített Steam-kiadás

A 2024. novemberi 20. évfordulós frissítés óta a Half-Life 2 alapjáték
**tartalmazza az Episode One-t és Episode Two-t is**, a főmenüből indíthatók,
és az előző rész befejezése után automatikusan következnek. A régi, önálló
Episode One alkalmazás a Steam könyvtár Eszközök (Tools) részébe került át, de
továbbra is elérhető azoknak a közösségi projekteknek, amelyek rá épülnek.
([Steam hírek](https://steamcommunity.com/app/220/allnews/))

Következmény: a felhasználó telepítésében egyetlen `Half-Life 2` mappa
(AppID 220) tartalmazza mindhárom kampány tartalmát: `hl2\` (alapjáték),
`episodic\` (Episode One, `ep1_pak.vpk`), `ep2\` (Episode Two,
`ep2_pak.vpk`), és a játék a jelenlegi, Valve által karbantartott
Source-ágon fut. A korábban külön Episode One (380) / Episode Two (420)
AppID-k ma a 220-hoz tartoznak.

**Tervezési alap ezért:** egy AccessMod, amely mindhárom kampányt
kiszolgálja. A bemondott saját menü szerkezete az egyesített kiadás
főmenüjét követi: játékválasztás (Half-Life 2 / Episode One / Episode
Two), azon belül új játék, fejezetválasztás és folytatás. A kampányt a
mod a pályanév előtagjából ismeri fel (HL2: `d1_`/`d2_`/`d3_`,
Episode One: `ep1_`, Episode Two: `ep2_`), a küldetésadatbázis pedig
kampányonként tagolódik (`missions/hl2|ep1|ep2/`).

### 2.2 Melyik kódágra építsünk?

Három elméleti út van:

**A) Source SDK 2013 singleplayer episodic mod (javasolt).**
Klasszikus `sourcemods` mod: saját `client.dll` + `server.dll` az SDK 2013
singleplayer kódjából (episodic konfiguráció), amely a Source SDK Base 2013
Singleplayer motoron fut, és a `gameinfo.txt` keresési útvonalaival mountolja
mindhárom kampány tartalmát (hl2 + episodic + ep2 VPK-k). Az egyesített
HL2 (AppID 220) önmagában nem ad mod-DLL betöltési felületet, ezért az
SDK Base igény megmarad; a telepítő mindkettőt ellenőrzi (220 és 243730). Az SDK kódja tartalmazza a HL2 és az
epizódok játéklogikáját, Alyx AI-ját (`npc_alyx`), fegyvereket és
entitásokat. A modbeállítás menete jól dokumentált közösségi leírásokban.
([Wazanator: SP mod setup](https://www.wazanator.com/tutorials/sp2013setup/),
[Steam útmutató](https://steamcommunity.com/sharedfiles/filedetails/?id=232923055))

Előny: teljes hozzáférés entitáslistához, AI node-graphhoz, játékosmozgáshoz,
HUD-hoz — vagyis mindenhez, ami a szkennerhez és az odavezetéshez kell.
Hátrány: a mod nem a jelenlegi HL2 exe-ben fut, hanem az SDK Base 2013
Singleplayer motoron (annak is jellemzően az `upcoming`/`incoming` bétaágán);
a 20. évfordulós kiadás javításai, Workshop-tartalma és új menüje nem érhető
el benne. A tartalom mountolását és az episodic pályák betöltését az első
mérföldkőben igazolni kell.

**B) Injektálás a jelenlegi HL2 exe-be (elvetve az első verzióhoz).**
A GTA Access Script Hook V-re épül; Source-hoz nincs ilyen hivatalos,
stabil hook-keretrendszer. A jelenlegi HL2 binárisokhoz visszafejtés,
szignatúra-keresés és minden Valve-frissítés utáni javítás kellene, miközben
nekünk nincs is licencünk a teszteléshez. Ez a legnagyobb kockázatú út,
csak akkor érdemes újra elővenni, ha az A) út valamilyen okból járhatatlan.

**C) Mapbase mint alap (tartalék / értékelendő).**
A Mapbase a Source SDK 2013 közösségi továbbfejlesztése singleplayer
modokhoz, episodic javításokkal, VScripttel és Windows/Linux CI-buildekkel.
([Mapbase build](https://deepwiki.com/mapbase-source/source-sdk-2013/3.1-build-architecture-overview))
Ha a vanilla SDK 2013 episodic ággal Alyx- vagy entitásproblémák jelentkeznek,
a Mapbase a következő jelölt; cserébe nagyobb, kevésbé átlátható kódbázist és
saját binárisokat hoz. A 0. mérföldkő egyik feladata ennek eldöntése egy
rövid próbával.

### 2.3 Az SDK repo jelenlegi állapota — figyelmeztetés

A Valve hivatalos SDK 2013 repója
([ValveSoftware/source-sdk-2013](https://github.com/ValveSoftware/source-sdk-2013))
ma a HL2, HL2:DM és TF2 kódját tartalmazza, Windowson Visual Studio 2022-t
(MSVC v143, x86/x64 build tools, Windows SDK) és Python 3.13+-t kér, Linuxon
podman/Steam Runtime buildeket támogat. A repo az évek során átszerveződött
(a TF2 kód bekerült, a buildrendszer modernizálódott), ezért **nem vehető
biztosra, hogy a jelenlegi master ág változtatás nélkül tartalmazza a régi
singleplayer episodic projektkonfigurációt** (`Client (Episodic)` /
`Server (Episodic)`). A 0. mérföldkőben ezt ellenőrizni kell; ha hiányzik,
régebbi commit vagy a Mapbase `sp` ága a kiindulópont. Az SDK a Source 1 SDK
licenc alatt, nem kereskedelmi célra használható.

## 3. Build környezet

- A célbinárisok **32 bites Windows DLL-ek** (`client.dll`, `server.dll`),
  mert a felhasználó Windowson játszik, és az SDK Base 2013 Singleplayer is
  32 bites.
- **Keresztfordítás Linuxról mingw-vel nem reális**: az SDK MSVC ABI-ra,
  VPC-generált projektekre, előfordított `.lib`-ekre és Windows-specifikus
  fejlécekre épül. Linuxon a kód Linux `.so`-vá fordítható (Steam Runtime),
  ami szintaxis- és logikaellenőrzésre jó, de a felhasználónak nem adható oda.
- Reális buildutak, sorrendben:
  1. **GitHub Actions `windows-latest` CI** Visual Studio 2022-vel — a
     Mapbase is így épít Windows DLL-eket. A CI minden változtatásra
     előállítja a tesztcsomagot (zip), amit a felhasználó letölt és bemásol
     a `steamapps\sourcemods\` mappába. Ez nem igényel a felhasználótól
     fejlesztőeszközt.
  2. Tartalék: a felhasználó gépén Visual Studio 2022 Community — csak ha a
     CI valamilyen okból nem működik, mert ez a felhasználóra hárítja a
     build terheit.
- A tiszta logikát (szkenner-matematika, A* útvonaltervezés, beszédsor,
  irány-/távolságszámítás) külön, motorfüggetlen modulokba kell szervezni,
  hogy Linuxon egységtesztekkel ellenőrizhető legyen játék nélkül is.

## 4. Architektúra

```
server.dll                          client.dll
┌─────────────────────────┐        ┌──────────────────────────────┐
│ Entitás-szkenner        │  user  │ Beszédszolgáltatás (Tolk)    │
│ (gEntList, kategóriák)  │ message│  - prioritásos üzenetsor     │
│ Útvonaltervezés         │ ─────► │ Saját akadálymentes menü     │
│ (AI node-graph, A*)     │        │  (VGUI panel, billentyűzet)  │
│ Küldetéslépés-motor     │ ◄───── │ Odavezetés-steering          │
│ (adatbázis, triggerek)  │ parancs│  (CreateMove: mozgás, nézés, │
│ Állapotfigyelés         │        │   gombok)                    │
└─────────────────────────┘        │ Felirat-elfogás (closecaption)│
                                   └──────────────────────────────┘
```

- A **szerver oldal** látja a teljes entitáslistát és az AI node-graphot,
  ezért a szkenner, az útvonaltervezés és a küldetéslépés-motor ott fut.
  Singleplayerben a szerver és kliens egy folyamatban van, de a
  szétválasztást érdemes megtartani: a beszéd és a menü kliensoldali,
  a világállapot szerveroldali, köztük felhasználói üzenetek (user message)
  és konzolparancsok közlekednek.
- A **kliens oldal** beszél (Tolk), menüt rajzol, és az odavezetés
  mozgását a játékos bemeneteként valósítja meg (lásd 6. pont), így a
  mozgásfizika és a predikció a megszokott módon működik.

## 5. Beszéd: Tolk + NVDA, magyarul

- A **Tolk** képernyőolvasó-absztrakciós DLL: NVDA-t, JAWS-t és más
  olvasókat támogat, SAPI/OneCore tartalékkal, C/C++ API-val, x86 builddel.
  LGPLv3 licencű; az NVDA klienskönyvtár LGPL-2.1. A DLL-eket módosítatlanul,
  külön fájlként, licencszövegekkel együtt szállítjuk a mod `bin` mappájában,
  futásidőben töltjük be.
  ([Tolk dokumentáció](https://github.com/boz700908/tolk/blob/HEAD/docs/README.md))
- A felhasználó NVDA-ja magyar hanggal beszél, ezért minden bemondás
  **magyar szöveg** (UTF-16 a Tolk felé). A játék saját nevei (Alyx, Combine)
  változatlanul maradnak.
- **Üzenetsor prioritásokkal**, hogy a beszéd ne torlódjon:
  1. Kritikus: veszély, alacsony életerő, elakadás, hiba.
  2. Állapot: cél elérve, ajtó nyílik/zárva, fegyverváltás.
  3. Szkenner- és menüválaszok (azonnali, megszakítja az alacsonyabbat).
  4. Háttér: feliratok, környezetleírás (eldobható, ha elavult).
  Minden kategóriában csak a legfrissebb üzenet él; a felhasználó
  billentyűvel megszakíthatja a beszédet, és visszakérdezheti az utolsó
  üzenetet (üzenettörténet).
- Javasolt billentyűk (konfigurálható, ütközésmentesre hangolva):
  - `PageDown` / `PageUp`: szkenner következő/előző elem
  - `Shift+PageDown` / `Shift+PageUp`: szkenner kategóriaváltás
  - `Home`: odavezetés a kiválasztott elemhez/célhoz (ismételt nyomás: leállítás)
  - `End`: „hol vagyok / mi a cél" állapotbemondás
  - `H`: gyors életerő- és páncélbemondás (`accessmod_health`);
    alacsony életerőnél automatikus figyelmeztetés 50/30/15 HP
    küszöbnél, ismétlésvédelemmel (csak jelentős további csökkenéskor
    ismétel, gyógyuláskor a szint visszaáll; küszöbök convarokkal
    állíthatók: `accessmod_health_*`)
  - `Insert` környéki vagy `F6`–`F9`: életerő, lőszer, fegyver, iránytű
  - Beszéd megszakítása és utolsó üzenet ismétlése külön billentyűn.
  A pontos kiosztást a felhasználóval egyeztetjük az 1. mérföldkőnél,
  figyelembe véve az NVDA saját billentyűit.

## 6. Automatikus odavezetés (1. prioritás)

### 6.1 Útvonaltervezés: AI node-graph

A HL2 NPC-k nem navmesh-t, hanem a pályakészítő által kézzel elhelyezett
**AI node-graphot** használnak: `info_node` pontok hálózatát, amely a pálya
betöltésekor `.ain` fájlba fordul (`maps/graphs/`). A node-ok között
kapcsolatok vannak, típussal (földi mozgás, ugrás, mászás stb.).
([Nodegraphok](https://valvedev.info/guides/nodegraphs-the-key-to-intelligent-npcs/))

Terv:
- Szerveroldalon elérjük a node-graphot (`CAI_Network` / `g_pAINetwork`
  környéke az SDK kódban), és **A\*** keresést futtatunk rajta a játékoshoz
  legközelebbi node-tól a célhoz legközelebbi node-ig.
- A kapcsolatok költségébe beszámítjuk a típust: a földi kapcsolat olcsó,
  az ugrás/mászás drága vagy tiltott (konfigurálható), a zárt ajtón átvezető
  kapcsolat büntetést kap, amíg az ajtó ki nem nyílik.
- Az útvonalat egyszerűsítjük (egyenes szakaszok összevonása, látóvonal-
  ellenőrzés trace-szel), és útpontlistaként küldjük a kliensnek.
- Korlát: a node-graph az NPC-k számára készült, helyenként ritka vagy
  hiányos lehet a játékos útvonalán (pl. fejtörő-területek, keskeny párkányok).
  Ilyen helyeken a küldetéslépés-adatbázis kézi útpontjai egészítik ki
  (lásd 8. pont). Ahol nincs node, ott egyenes vonalú „beacon" vezetés és
  elakadáskezelés a tartalék.

### 6.2 Mozgásvezérlés

- Kliensoldalon, a `CreateMove` ponton írjuk felül a `CUserCmd` mezőit:
  `viewangles` (nézési irány az útpont felé, simított fordulással),
  `forwardmove`/`sidemove` (sebesség), `buttons` (`IN_JUMP`, `IN_DUCK`,
  `IN_USE`, `IN_SPEED` sprinthez). Így a játékos pontosan úgy mozog, mintha
  a felhasználó irányítaná — a fizika, ütközés és predikció változatlan.
- A felhasználó bármely mozgásbillentyűvel vagy egérmozdulattal
  **azonnal megszakíthatja** az odavezetést; ezt bemondjuk.
- Sebesség: alapból séta, egyenes szakaszokon futás; cél közelében lassítás,
  megállás a célponttól megadott távolságban, a cél felé fordulva.

### 6.3 Ajtók, liftek, létrák, ugrás

- **Ajtók** (`func_door`, `prop_door_rotating`): az útvonal ajtó előtti
  megállópontot kap; a mod bemondja („Ajtó előtt állsz"), `IN_USE`-szal
  nyit, megvárja a nyitott állapotot, majd továbbmegy. Zárt ajtónál
  bemondja, hogy zárva van, és a küldetéslépés-adatbázis mondja meg,
  mi a teendő (pl. Alyx nyitja, kapcsoló kell).
- **Liftek** (`func_tracktrain`, `func_movelinear`): beszállás az
  útpontig, gombhasználat a lépésadatbázis szerint, várakozás a mozgás
  végéig, kiszállás. Ez pályánként egyedi kezelést igényelhet.
- **Létrák** (`func_useableladder`): külön állapotgép — odavezetés a létra
  aljához/tetejéhez, `IN_USE`, mászás előre mozgással, kilépés felül.
- **Ugrás/guggolás**: az útpont jelölheti, hogy ugrás vagy guggolás kell;
  a mod időzítve adja a gombot, és bemondja előtte („Ugrás következik").
- **Víz, veszélyes területek**: a szkenner és az útvonaltervező kerüli vagy
  jelzi őket; zuhanásveszélynél megáll és figyelmeztet.

### 6.4 Elakadásérzékelés és helyreállítás

- Figyeljük a haladást: ha a játékos adott idő alatt nem kerül közelebb a
  következő útpontra, elakadásnak tekintjük.
- Helyreállítási lépcsők, sorban: újratervezés másik node-on át; rövid
  hátralépés és oldalazás; ugrás/guggolás próbálása; végül megállás és
  bemondás („Elakadtam, előtted fal van" — az akadály irányával), kézi
  továbbhaladási lehetőséggel. Végső, külön kapcsolható tartalék a
  célponthoz teleportálás, ahogy más accessmodok is kínálják — alapból ki.
- Minden elakadást naplózunk (pálya, koordináta, cél), hogy a
  lépésadatbázist javítani tudjuk a felhasználó visszajelzése alapján.

## 7. Objektumszkenner (2. prioritás)

- Szerveroldalon a globális entitáslistából (`gEntList`,
  `FindEntityByClassname` és társai) gyűjtjük az entitásokat, kategóriákba
  sorolva osztálynév alapján:
  - **Társak**: `npc_alyx`, `npc_dog`, `npc_citizen`, `npc_barney`
  - **Ellenségek**: `npc_combine_s`, `npc_metropolice`, `npc_zombie`,
    `npc_fastzombie`, `npc_poisonzombie`, `npc_headcrab*`, `npc_manhack`,
    `npc_rollermine`, `npc_antlion*`, `npc_stalker`, `npc_turret_*`,
    `npc_strider`, `npc_hunter` (Ep1-ben a főbbek), `npc_barnacle`
  - **Ajtók és átjárók**: `func_door*`, `prop_door_rotating`,
    `func_areaportal` (kizárva, technikai)
  - **Kapcsolók és használható tárgyak**: `func_button`, `func_rot_button`,
    töltőállomások (`item_healthcharger`, `item_suitcharger`)
  - **Felvehető tárgyak**: `item_healthkit`, `item_healthvial`,
    `item_battery`, lőszerek (`item_ammo_*`), fegyverek (`weapon_*`)
  - **Veszélyek**: `env_fire`, `trigger_hurt` (óvatosan, sok technikai
    trigger van), robbanó hordók (`prop_physics` modell alapján),
    `npc_grenade_frag`, energiagömbök
  - **Célpont**: az aktuális küldetéslépés célja (lásd 8. pont)
- Minden elemhez magyar név tartozik egy szótárfájlból (pl. `npc_zombie` →
  „zombi", `item_healthkit` → „elsősegélycsomag"), ismeretlen osztálynál a
  nyers osztálynév hangzik el, hogy ne vesszen el információ.
- Bemondás: „Zombi, 8 méter, előtted balra" — távolság méterben (a Source
  egység kb. 2,54 cm, azaz 1 egység = 1 hüvelyk), irány a nézési irányhoz
  képest 8 irányban (előtted, előtted jobbra, jobbra, mögötted jobbra,
  mögötted, stb.), opcionálisan szintkülönbség („fölötted/alattad").
- Szűrés: hatótávolság kategóriánként (ellenség nagyobb, tárgy kisebb),
  láthatóság trace-szel jelölve („fal mögött"), halott NPC-k kizárva vagy
  külön jelölve, duplikátumok összevonva („3 zombi" csoportosítás opció).
- A lista élő: mozgás közben frissül, a kiválasztás megmarad, ha az elem
  még létezik; `Home` odavezet a kiválasztott elemhez, másik billentyű
  csak felé fordítja a nézetet (célzássegítés előkészítése).
- Állapotbemondás külön: életerő, páncél, fegyver és lőszer, iránytű,
  aktuális pálya és küldetéslépés.

## 8. Küldetéslépés-adatbázis

A HL2-ben nincs géppel olvasható „küldetéscél": a haladást triggerek,
szkriptelt jelenetek és Alyx párbeszédei vezérlik. Ezért pályánként kézi
adatbázis készül (KeyValues/JSON szövegfájl a modban), lépésenként:

- azonosító, pályanév (pl. `ep1_citadel_00`),
- magyar utasítás („Kövesd Alyxot a rámpához"),
- cél: entitásnév/osztály vagy koordináta, esetleg kézi útpontok,
- művelet típusa: odavezetés, követés (Alyx), használat, várakozás,
  harc, fejtörő-segítség, átugrás,
- teljesülési feltétel: trigger aktiválódása, távolság, entitás állapota,
  pályaváltás.

Az adatbázis kampányonként tagolódik, a kampányt a pályanév előtagja adja:

```
resource/accessmod/missions/
  hl2/<pályanév>.txt    Half-Life 2   (d1_ / d2_ / d3_)
  ep1/<pályanév>.txt    Episode One   (ep1_)
  ep2/<pályanév>.txt    Episode Two   (ep2_)
```

Pályák kampányonként: HL2 `d1_trainstation_01`-tól `d3_breen_01`-ig
(14 fejezet), Episode One `ep1_citadel_00`–`04` és `ep1_c17_00`–`06`
(5 fejezet), Episode Two `ep2_outland_01`-tól (7 fejezet). A fejezetek
kezdőpályái a `shared/campaign.h` táblában vannak; az Episode Two
kezdőpályák az első játékbeli teszten igazolandók.
([Pályalista](https://wiki.sourceruns.org/Half-Life-2-Episode-One-Maps.html))

Annotálási sorrend (felhasználói döntés): a történet elejétől haladunk,
vagyis előbb a Half-Life 2 kampánya (`d1_trainstation_01`-től: G-Man
bevezető, érkezés City 17-be, Barney és Alyx első jelenetei), utána az
Episode One, végül az Episode Two. Az EP1/EP2 adatbázis szerkezete és
mintái megmaradnak későbbi bővítésre.

Annotációs munkafolyamat játéklicenc nélkül:
1. A modba építünk egy diagnosztikai konzolparancsot, amely az aktuális
   pálya entitásait (osztály, név, koordináta) és a játékos helyzetét
   naplófájlba írja.
2. A felhasználó betölti a pályát, lefuttatja a parancsot, és elküldi a
   naplót. Ebből, a pálya ismert felépítéséből és a felhasználó játékbeli
   tapasztalatából áll össze a lépésadatbázis.
3. A felhasználó teszteli a lépéseket sorban; az elakadások naplói alapján
   finomítunk.

Ez a projekt leginkább munkaigényes része hosszú távon: az első pálya
lépései néhány alkalom, egy teljes kampány lépésadatbázisa sok iteráció,
mindhárom kampányé pedig ennek többszöröse. Ezért mérföldkövenként,
kampányonként és pályaszakaszonként haladunk, a történet sorrendjében:
Half-Life 2, Episode One, Episode Two.

## 9. Menüfelolvasás (3. prioritás)

A főmenüt a zárt forrású GameUI DLL kezeli; az SDK csak az `IGameUI`
interfészt adja, amelyen keresztül a kliens DLL **saját főmenü-panelt**
tehet a beépített helyére (`SetMainMenuOverride`), a parancsokat pedig a
GameUI hajtja végre (`SendMainMenuCommand`). A beépített menü elemeinek
fókuszát és szövegét kívülről, támogatott módon nem lehet lekérdezni;
a VGUI panelek DLL-határokon átnyúló kezelése ismert stabilitási kockázat.
([IGameUI](https://deepwiki.com/chaymaster/SourceSDK2013-Swelter/4.3-game-ui-interface),
[menüszerkesztés tapasztalatok](https://steamcommunity.com/app/211/discussions/1/4739443320526514103/))

Reális lehetőségek, sorrendben:

1. **Saját bemondott menü (M0-ban megvalósítva vázként).** Az egyesített
   kiadás főmenüjének szerkezetét követi, Tolk-bemondással, F2-vel
   nyílik, F3 következő elem, F4 kiválasztás, F5 vissza:
   - Főmenü: Folytatás / Játékválasztás / Beállítások / Kilépés
   - Játékválasztás: Half-Life 2 / Episode One / Episode Two / Vissza
   - Kampány: Új játék / Fejezetválasztás / Folytatás / Vissza
   - Fejezetválasztás: a kampány fejezetei (HL2 14, EP1 5, EP2 7) + Vissza
   - Beállítások: beszéd, alacsony-HP figyelmeztetés, harcsegítség foka,
     automatikus tüzelés kapcsolók
   A műveleteket konzolparancsokkal hajtjuk végre (`map <kezdőpálya>`,
   `load quick`, `quit`), a beállításokat convarokkal. Az állapotgép
   motorfüggetlen (`shared/spoken_menu.h`), Linuxon egységtesztelt.
   Későbbi finomítás: mentéslista bemondása, folytatás kampányonként
   külön mentésből, nehézségi fok és egyéb beállítások.
2. **Beállítások saját felületen.** Hangerő, felirat, nehézség és az
   accessmod saját opciói convar-alapú, bemondott listában; a GameUI
   beállítási ablakait nem kell megnyitni.
3. **GameUI menü felolvasása (későbbi, kockázatos).** A VGUI fókusz és
   panelek belső elérése hookolással vagy a panelhierarchia bejárásával
   elvileg lehetséges, de törékeny és nehezen tesztelhető licenc nélkül.
   Csak akkor érdemes, ha az 1–2. pont nem fedi le a felhasználó igényét.
4. **Külső OCR-es segédprogram (tartalék).** Képernyőkép + OCR + Tolk,
   külön folyamatban. Működik menükre, de lassú, hibázhat, és a játék
   állapotát nem ismeri. Csak végső tartalék.

Fontos: mivel a mod az SDK Base 2013 motoron fut, a menü az SDK-s mod
menüje lesz, nem a 20. évfordulós HL2 új menüje — a saját akadálymentes
menü ezt a különbséget gyakorlatilag eltünteti a felhasználó számára.

## 10. Átvezető jelenetek, feliratok és állapot

A HL2-ben nincsenek klasszikus, irányítást elvevő cutscene-ek;
szkriptelt jelenetek (choreographed scenes) vannak, amelyek alatt a
játékos többnyire mozoghat és nézhet körbe, miközben Alyx és mások
beszélnek és cselekszenek. A felhasználó kérése: ezeket a mod külön
jelezze. Megvalósítás (részletek: 17.5 pont):

- Szerveroldalon a `logic_choreographed_scene` / `scripted_scene`
  entitások (`CSceneEntity`, `sceneentity.cpp`) indulását, végét és
  beszédsorait hookoljuk (patch: `StartPlayback`, `OnSceneFinished`,
  `DispatchStartSpeak`), és `AccessModScene` user message-ben küldjük a
  kliensnek az entitásnevet, a koreografiafájlt (.vcd), a beszélő
  osztályát/nevét és a beszédsor hangtokenjét.
- A kliens a jelenetet a kampányonkénti jelenetadatbázishoz
  (`resource/accessmod/scenes/<hl2|ep1|ep2>/<pályanév>.txt`) illeszti,
  és a motorfüggetlen `shared/scene_monitor.h` állapotgép dönt:
  bemondás („Jelenet kezdődik: …", leírás, beszélők, párbeszéd-
  összefoglalás, teendő; „Jelenet vége. Új feladat: …"), beszélőváltás
  jelzése, odavezetés/lépésváltás szüneteltetése jelenet alatt.
- Szűrés: NPC egysoros válaszok (`instanced_scripted_scene`) és
  idle/background koreografiák soha nem jelződnek; alapból csak az
  adatbázisban ismert, fontos jelenetek mondódnak be
  (`accessmod_scene_announce` 0/1/2). Minden jelenetesemény naplózódik,
  ebből pontosítjuk az illesztéseket.
- J billentyű (`accessmod_scene_repeat`): aktuális/legutóbbi
  jelenetleírás ismétlése. A jelenetadatbázis annotálása a történet
  sorrendjében halad, a HL2 elejével (G-Man bevezető, Breen beszéde,
  Barney és Alyx első jelenetei).

- A kliens SDK tartalmazza a felirat-HUD kódját; a megjelenő felirat
  tokenjét el tudjuk fogni, és a szövegét a felhasználó telepítéséből,
  futásidőben beolvasott `episodic\resource\closecaption_english.txt`
  fájlból keressük ki (a fájlt nem szállítjuk a moddal). A bemondás angol
  szöveg magyar hanggal történik; később magyar fordítószótár adható hozzá
  a legfontosabb sorokhoz. Ismétlődő feliratokat szűrünk, a felirat
  alacsony prioritású, megszakítható.
- Állapotbemondások: életerő/páncél változása küszöbökkel, fegyverváltás,
  lőszer kifogyása, mentési pont elérése, pályaváltás, Alyx állapota
  („Alyx megállt / továbbmegy / rád vár") — utóbbi az odavezetéshez is
  fontos jelzés.

## 11. Célzássegítés

- Célpont-rögzítés billentyűparanccsal (T / Shift+T / U / K), a
  részletek és a 0. mérföldkőben elkészült váz a 17.7 pontban.
  Később a szkennerből is kiválasztható lesz a célpont.
- Találat-, ölés- és célpontvesztés-bemondás, újratöltés-jelzés már a
  vázban megvan; fegyverenként eltérő viselkedés később (gravitációs
  fegyver külön: tárgyak felvétele/elengedése bemondással,
  energiagömbök kezelése a Citadella szakaszban).
- Csak singleplayerben, a felhasználó saját játékában működik; semmilyen
  többjátékos előnyt nem ad.

## 12. Mérföldkövek és becsült munkamennyiség

A becslések fejlesztői munkamennyiséget jelentenek (nem naptári időt), és
minden mérföldkő a felhasználó tesztelésével zárul. A teszteléshez minden
alkalommal zip-csomag, magyar telepítési leírás és rövid tesztlista jár,
a mod naplófájlt ír, amit hiba esetén a felhasználó visszaküld.

### 0. Technikai bizonyíték — „betöltődik és beszél"
- SDK-ág kiválasztása (vanilla SDK 2013 SP episodic vagy Mapbase), CI-build
  Windows DLL-ekkel, modváz `gameinfo.txt`-vel, mindhárom kampány
  tartalmának mountolása, mindhárom kezdőpálya betöltése
  (`d1_trainstation_01`, `ep1_citadel_00`, `ep2_outland_01`),
  bemondott játékválasztó menü (F2) működése.
- Tolk betöltése, magyar bemondás induláskor („AccessMod betöltve"),
  diagnosztikai entitásnaplózó parancs.
- Becslés: **2–4 fejlesztői alkalom**, ebből a legtöbb a build- és
  mountolási bizonytalanság tisztázása.
- Felhasználói teszt: telepítés `sourcemods` mappába, indítás, bemondás
  ellenőrzése, napló visszaküldése.

### 1. Szkenner és állapotbemondás
- Kategóriák, magyar nevek, távolság/irány, billentyűk, üzenetsor,
  életerő/lőszer/fegyver bemondása.
- Becslés: **2–3 alkalom**.
- Teszt: az első pályán körbenézés szkennerrel, Alyx és tárgyak
  megtalálása, bemondások érthetősége és sebessége.

### 2. Odavezetés az első pályaszakaszon
- Node-graph A*, steering, ajtókezelés, elakadáskezelés, küldetéslépések
  a történet elejére (`d1_trainstation_01` és folytatása: vonat, csarnok,
  forgókapuk, ellenőrzés, Barney és Alyx első jelenetei), célbemondás,
  jelenet alatti odavezetés-szünet éles igazolása.
- Becslés: **4–6 alkalom**, több tesztkörrel; ez a projekt magja.
- Teszt: végigvezetés az első szakaszon, elakadások jelentése naplóval.
  (Az első szakasz a történet eleje: `d1_trainstation_01` és folytatása;
  a jelenetjelzés odavezetés-szüneteltetése itt igazolandó élesben.)

### 3. Saját akadálymentes menü finomítása
- A menü váza M0-ban kész (játékválasztás, fejezetek, folytatás,
  beállítások). Itt: mentéslista, kampányonkénti folytatás, nehézségi
  fok, hangerő/felirat beállítások bemondással.
- Becslés: **2–3 alkalom**.
- Teszt: játék indítása és mentés betöltése látás nélkül, csak a menüvel.

### 4. Célzássegítés és feliratok
- Célra rögzítés, találatjelzés, closecaption bemondás.
- Becslés: **3–4 alkalom**.
- Teszt: első harci szakaszok (zombik, Combine), feliratok követhetősége.

### 5. Pályánkénti bővítés
- Lépés- és jelenetadatbázis, speciális kezelések pályáról pályára, a
  történet sorrendjében: előbb a teljes Half-Life 2 (járműves szakaszok,
  Ravenholm), utána az Episode One (liftek, sötét Lowlife, Exit 17
  kísérő szakasz), végül az Episode Two (autós szakaszok, Strider-harc).
- Becslés: pályánként **2–5 alkalom**, a szakasz nehézségétől függően;
  mindhárom kampány teljes lefedése hosszú távú, iteratív munka, a
  sorrendet a felhasználó határozza meg.

## 13. Kockázatok

1. **Build- és mountolási bizonytalanság (legnagyobb kockázat).** Az SDK
   repo átszerveződése és az SDK Base 2013 SP bétaága miatt nem garantált,
   hogy az episodic mod elsőre fordul és betölti mindhárom kampány
   pályáit. Külön bizonytalanság: az SDK Base tartalma régebbi állapot,
   mint az egyesített HL2 20. évfordulós tartalma; ha az SDK Base
   VPK-i nem elég frissek vagy hiányosak, az egyesített telepítés
   (`..\Half-Life 2\episodic\ep1_pak.vpk` stb.) közvetlen mountolása
   lehet szükséges — a `gameinfo.txt`-ben előkészítve, kikapcsolva van,
   és a friss pályák kompatibilitása a 2013-as motorral csak
   játékbeli teszttel derül ki. Ugyanígy igazolandó az
   `AdditionalContentId 220` szerepe és a VPK-sorrend.
   Licenc és Windows tesztgép nélkül ezt csak CI + felhasználói teszt
   tudja igazolni. Enyhítés: 0. mérföldkő kizárólag erre, Mapbase tartalék.
2. **Node-graph minősége a játékos útvonalán.** A node-ok NPC-kre készültek;
   fejtörő- és párkányszakaszokon hiányozhatnak. Enyhítés: kézi útpontok a
   lépésadatbázisban, elakadáskezelés, teleport-tartalék kapcsolhatóan.
3. **Szkriptelt jelenetek és Alyx viselkedése.** A haladás gyakran Alyx
   szkriptjétől függ (ajtónyitás, várakozás, felvonók). Ha a játékos
   „rossz" helyen áll, a jelenet elakadhat. Enyhítés: lépésenkénti
   várakozási pontok, Alyx-állapot bemondása, lépés átugrása opció.
4. **Menü-hozzáférés.** A GameUI belső felolvasása törékeny; a saját menü
   ezt megkerüli, de a GameUI beállítási ablakai továbbra sem lesznek
   felolvasva. Enyhítés: minden fontos beállítás saját felületen.
5. **Beszédtorlódás.** Harc közben sok esemény történik; rosszul hangolt
   prioritásokkal a beszéd használhatatlanná válik. Enyhítés: prioritásos
   sor, kategóriánkénti eldobás, felhasználói hangolás.
6. **Frissítések.** A Steam SDK Base vagy a HL2 tartalom frissítése
   megváltoztathatja a mountolást. Enyhítés: verziózott tesztcsomagok,
   naplózás, gyors újrabild CI-ből.

## 14. Nyitott kérdések

- Billentyűzet+egér vagy kontroller a vezérlés? (A billentyűkiosztást és
  az odavezetés megszakítását befolyásolja.)
- Melyik billentyűk szabadok a felhasználó kiosztásában a szkennerhez és
  az odavezetéshez, az NVDA billentyűivel együtt?
- Mennyire legyen „önjáró" az odavezetés: csak célhoz vezetés, vagy
  küldetéslépéseket is végezzen el automatikusan (használat, várakozás)?
- A feliratok angol bemondása megfelelő-e, vagy készüljön magyar fordítás
  a párbeszédekhez is?
- (Eldöntve: a történet elején kezdünk, a Half-Life 2 kampánya az első;
  az annotálás sorrendje HL2 → Episode One → Episode Two.)

## 15. Jogi megjegyzés

A mod kizárólag saját kódot, saját adatfájlokat (lépésadatbázis, magyar
névszótár) és a Tolk/NVDA kliens DLL-eket tartalmazza azok licencével.
**Játékfájlokat — pályákat, modelleket, hangokat, feliratfájlokat — nem
terjeszt**; ezeket a felhasználó saját, megvásárolt Steam-telepítéséből
mountolja futásidőben. Az SDK kódja a Source 1 SDK licenc alatt,
nem kereskedelmi célra használható. A mod singleplayer, a felhasználó
saját játékában működik.

## 16. Első mérföldkő — építési specifikáció (végrehajtható)

Cél: bizonyítani, hogy a mod betöltődik a felhasználó Steam-telepítése alá,
mindhárom kampány (Half-Life 2, Episode One, Episode Two) első pályája
elindul a bemondott játékválasztó menüből, az NVDA magyarul megszólal, és
alap állapotbemondás működik. Ebben a mérföldkőben még nincs szkenner és
odavezetés — csak az a technikai alap, amire azok épülnek.

Fontos pontosítás: a mod **Steam alá, `sourcemods` modként** települ
(`hl2_accessmod` mappába), mindhárom kampány tartalmát mountolja, de a
motor a Source SDK Base 2013 Singleplayer (lásd 2.2 pont), mert az
egyesített HL2 nem tölt be mod-DLL-t. Nem a jelenlegi HL2
exe-be injektálunk. Ha a mountolás vagy az episodic kód ezen az ágon nem
működik, a döntési fa (16.7) lép életbe, nem kezdünk csendben másik irányba.

### 16.1 Fájlstruktúra

```
hl2-ep1-accessmod/
  PLAN.md                  (ez a terv)
  README.md                (magyar telepítési és tesztelési útmutató)
  src/                     (SDK-alapú forrás, csak a módosított/új fájlok
                            jelölésével; a teljes SDK nem kerül a repóba,
                            CI tölti le a rögzített commitot)
    accessmod/
      speech.h/.cpp        (Tolk betöltés, prioritásos üzenetsor)
      accessmod_client.cpp (kliens inicializálás, konzolparancsok)
      accessmod_server.cpp (szerver inicializálás, entitásnapló)
      entity_dump.cpp      (diagnosztikai entitáslista naplóba)
      status.cpp           (életerő/páncél/fegyver bemondás)
    patches/               (az SDK fájlokhoz szükséges minimális módosítások,
                            diff formában, indoklással)
  mod/                     (a telepíthető mod mappa váza)
    gameinfo.txt
    cfg/accessmod.cfg      (billentyűk, alapbeállítások)
    resource/              (magyar névszótár később; M0-ban üres)
    bin/                   (CI tölti fel: client.dll, server.dll,
                            Tolk.dll, nvdaControllerClient32.dll,
                            licencszövegek)
  ci/
    build-windows.yml      (GitHub Actions workflow sablon)
  tools/
    package.py             (zip csomag összeállítása, verziószám, ellenőrzőösszeg)
```

### 16.2 Build lépések (CI, Windows)

1. A workflow rögzített SDK-commitot tölt le (vanilla SDK 2013 vagy Mapbase,
   a 16.7 döntés szerint), alkalmazza a `src/patches/` módosításokat és
   bemásolja az `src/accessmod/` fájlokat a megfelelő kliens/szerver
   projektekbe.
2. VPC-vel projektfájlokat generál, majd MSBuilddel, Visual Studio 2022
   toolsettel, `Release`, `Platform=x86` beállítással fordítja a
   `Client (Episodic)` és `Server (Episodic)` projekteket (vagy az adott
   ág megfelelőit).
3. A Tolk x86 DLL-jeit és licencszövegeit a `mod/bin/` mappába másolja.
4. `tools/package.py` zipet készít:
   `hl2_accessmod_m0_<verzió>.zip`, benne a `hl2_accessmod/`
   modmappa, README és SHA-256 ellenőrzőösszeg.
5. Ha a fordítás elbukik, a CI naplója alapján javítunk; a felhasználó
   csak működő csomagot kap, buildhibát nem kell diagnosztizálnia.

Helyben, Linuxon csak a motorfüggetlen logika (beszédsor, névszótár,
irány-/távolságszámítás) egységtesztje fut; a DLL-fordítás CI-feladat.

### 16.3 `gameinfo.txt` lényege

- `SteamAppId 243730` (Source SDK Base 2013 Singleplayer),
  `AdditionalContentId 220` (egyesített Half-Life 2; a régi 380/420
  epizód-AppID-k ma ide tartoznak), `type singleplayer_only`.
- Keresési útvonalak sorrendben: a mod saját mappája (`|gameinfo_path|.`,
  `gamebin |gameinfo_path|bin`), majd ep2, episodic és hl2 VPK-k az
  SDK Base telepítéséből (`|all_source_engine_paths|ep2/ep2_pak.vpk`,
  `episodic/ep1_pak.vpk`, `hl2/hl2_pak.vpk`), a kampánymappák, végül
  `platform`. Így mindhárom kampány pályái (`d1_`/`d2_`/`d3_`, `ep1_`,
  `ep2_`) egy modból elérhetők.
- Bizonytalanságok, az M0 első tesztjén tisztázandók: a pontos VPK-lista
  és sorrend; az `AdditionalContentId 220` tényleges szerepe; és hogy az
  SDK Base régebbi tartalma elég-e, vagy az egyesített telepítés friss
  tartalmát kell közvetlenül mountolni
  (`|all_source_engine_paths|../Half-Life 2/episodic/ep1_pak.vpk` stb. —
  a `gameinfo.txt`-ben előkészítve, kikapcsolva). A friss pályák
  kompatibilitása a 2013-as motorral nem garantált.

### 16.4 Kódszintű feladatok M0-ban

1. **Beszédmodul (kliens):** Tolk DLL dinamikus betöltése a mod `bin`
   mappájából; inicializáláskor bemondás: „AccessMod betöltve. NVDA
   észlelve." Ha nincs képernyőolvasó: SAPI tartalék és naplóbejegyzés.
   Prioritásos üzenetsor a 5. pont szerint, megszakítás és ismétlés
   konzolparanccsal (`accessmod_speech_stop`, `accessmod_speech_repeat`).
2. **Állapotbemondás (kliens):** `accessmod_status` parancsra életerő,
   páncél, aktuális fegyver és lőszer magyar bemondása; pályabetöltéskor
   pályanév és „kész" jelzés. `accessmod_health` parancsra (alapból a
   `H` billentyű) gyors életerő- és páncélbemondás, és automatikus
   alacsony-életerő figyelmeztetés 50/30/15 HP küszöbnél
   (`shared/health_monitor.h` állapotgép: csak küszöbátlépéskor és
   jelentős további csökkenéskor szól, gyógyuláskor visszaáll;
   `accessmod_health_warnings` és `accessmod_health_*_threshold`
   convarokkal állítható).
3. **Entitásnapló (szerver):** `accessmod_dump_entities` parancs az aktuális
   pálya entitásait (osztály, név, koordináta) és a játékos helyzetét
   `accessmod.log` fájlba írja a mod mappájába. Ez lesz a lépésadatbázis
   annotációjának alapja (8. pont).
4. **Jelenetjelzés:** szerveroldali hookok a `sceneentity.cpp`-ben
   (jelenet indulás/vége/beszédsor), `AccessModScene` user message,
   kliensoldali jelenetútmutató kampányonkénti jelenetadatbázissal
   (`scenes/hl2|ep1|ep2/`), `shared/scene_monitor.h` állapotgép
   (szűrés, ismétlésvédelem, beszélőritkítás, odavezetés-szünet),
   J billentyűs ismétlés, `accessmod_scene_*` convarok és
   `accessmod_scene_test` tesztbemondás. Minták: HL2 eleje
   (`d1_trainstation_01`) és EP1 nyitójelenetek szerkezeti mintaként,
   részleges illesztéssel, játékbeli igazolásra várva.
5. **Naplózás mindenhol:** betöltési lépések, Tolk-állapot, mountolt
   fájlok, hibák — időbélyeggel, hogy a felhasználó egy fájlt küldhessen
   vissza diagnózisra.
6. **Konfiguráció:** `cfg/accessmod.cfg` a billentyűkkel és kapcsolókkal
   (beszéd ki/be, SAPI engedélyezése, naplózás szintje), magyar
   megjegyzésekkel.
7. **Kampányfelismerés és bemondott menü:** `shared/campaign.h`
   (pályanév-előtag → kampány, fejezettáblák kezdőpályákkal) és
   `shared/spoken_menu.h` (menüállapotgép: főmenü, játékválasztás,
   kampány, fejezetek, beállítások), mindkettő motorfüggetlen és
   egységtesztelt. Kliensparancsok: `accessmod_menu` (F2),
   `accessmod_menu_next` (F3), `accessmod_menu_select` (F4),
   `accessmod_menu_back` (F5), `accessmod_menu_prev`. Pályabetöltéskor
   a kampány bemondása, küldetésfájl keresése kampánymappából.

### 16.5 Elfogadási feltételek (M0 kész, ha mind igaz)

- A zip kicsomagolása és a Steam újraindítása után a mod megjelenik a
  könyvtárban, elindul hibaüzenet nélkül.
- Induláskor az NVDA magyarul bemondja a betöltést.
- Az F2 bemondott menüben a játékválasztás működik, és mindhárom
  kampány első pályája betöltődik (`d1_trainstation_01`,
  `ep1_citadel_00`, `ep2_outland_01`), a kampány és pályanév
  bemondásával, hiányzó assetek nélkül.
- `accessmod_status` helyes életerő/fegyver bemondást ad.
- A HL2 új játék indításakor a G-Man jelenetet a mod külön jelzi
  („Jelenet kezdődik: G-Man bevezetője…", „Jelenet vége. Új feladat: …"),
  a J billentyű megismétli a jelenetleírást, és az
  `accessmod_scene_test` tesztbemondás is működik. Ha az illesztés nem
  talál, a napló jeleneteseményeiből rögzítjük a pontos entitásnevet
  és koreografiafájlt.
- A `H` billentyű bemondja az életerőt és a páncélt, és alacsony
  életerőnél (50/30/15 HP alatt) automatikus figyelmeztetés szól,
  folyamatos ismétlés nélkül.
- `accessmod_dump_entities` után a naplófájl tartalmazza az entitáslistát.
- A játék kilépésig stabil, nincs összeomlás a teszt alatt.

### 16.6 Felhasználói tesztelés menete

1. Letölti a zipet, kicsomagolja a
   `Steam\steamapps\sourcemods\` mappába (a README pontos, képernyőolvasóval
   követhető lépésekkel írja le, beleértve az SDK Base 2013 Singleplayer
   telepítését és bétaágának beállítását, ha szükséges).
2. NVDA futtatása mellett elindítja a modot a Steam könyvtárból.
3. Meghallgatja a betöltési bemondást; ha nincs beszéd, a README
   hibaelhárító része alapján ellenőrzi, és elküldi az `accessmod.log`
   fájlt.
4. Az F2 menüből elindítja a Half-Life 2 új játékot (a történet eleje),
   meghallgatja a G-Man jelenet jelzését, kipróbálja a J billentyűs
   jelenetismétlést, a fejezetválasztást egy másik kampányban is, az
   állapotbemondást és az entitásnaplót.
5. Visszajelzés egy rövid sablon alapján: indult-e, beszélt-e az NVDA,
   betöltődött-e a pálya, volt-e összeomlás, napló csatolva.

A teszt nem igényel fejlesztőeszközt és nem módosítja a felhasználó
eredeti HL2-telepítését; a mod mappa törlésével minden visszaállítható.

### 16.7 Döntési fa, ha az alap nem működik

1. Ha a vanilla SDK 2013 jelenlegi ága nem tartalmaz episodic
   singleplayer projektet: régebbi, rögzített commit használata.
2. Ha az episodic tartalom mountolása vagy Alyx/entitások hibásak:
   váltás Mapbase alapra, ugyanazzal a modstruktúrával.
3. Ha az SDK Base 2013 Singleplayer bétaága nem érhető el vagy nem indul
   a felhasználónál: a hiba napló alapján történő tisztázása, szükség
   esetén a felhasználó HL2-telepítésére épülő mountolás.
4. Csak ha mindhárom út járhatatlan, akkor kerül újra elő a jelenlegi
   HL2 exe-be injektálás lehetősége, külön kockázatértékeléssel és a
   felhasználó kifejezett jóváhagyásával.

## Források

- GTA Access — funkciók és minta: https://madnessinnsmouth.com/gta-access/
- HL2 20. évfordulós frissítés, epizódok a főmenüben:
  https://steamcommunity.com/app/220/allnews/
- Source SDK 2013 repo és buildleírás:
  https://github.com/ValveSoftware/source-sdk-2013
- Singleplayer mod beállítása (episodic, gameinfo, mountolás):
  https://www.wazanator.com/tutorials/sp2013setup/
- Mapbase buildrendszer (Windows CI):
  https://deepwiki.com/mapbase-source/source-sdk-2013/3.1-build-architecture-overview
- Tolk dokumentáció és licenc:
  https://github.com/boz700908/tolk/blob/HEAD/docs/README.md
- AI node-graphok HL2-ben:
  https://valvedev.info/guides/nodegraphs-the-key-to-intelligent-npcs/
- Episode One pályalista:
  https://wiki.sourceruns.org/Half-Life-2-Episode-One-Maps.html
- IGameUI és főmenü-felülírás:
  https://deepwiki.com/chaymaster/SourceSDK2013-Swelter/4.3-game-ui-interface

## 17. Kiegészítő felhasználói követelmények és a 0. mérföldkő állapota

### 17.1 Küldetésútmutató-rendszer

Felhasználói követelmény: legyen instrukció, hogyan kell haladni, és mi
az adott pályán a feladat. Megvalósítás:

- Kampányonként tagolt, pályánkénti lépésadatbázis magyar instrukciókkal
  (`mod/resource/accessmod/missions/hl2|ep1|ep2/<pályanév>.txt`):
  jelenlegi feladat,
  haladási irány, teendő (kapcsoló, tárgy, fejtörő, harc), mi történik
  utána. Formátum: `mod/resource/accessmod/missions/README.md`.
- Billentyűparancs a feladat megismétlésére (F7 / `accessmod_objective`)
  és fokozatos segítségre (F8 / `accessmod_hint`): általános cél →
  konkrét irány/művelet → lépésről lépésre.
- Automatikus bemondás lépésváltáskor; automatikus lépésváltás
  közelség alapján, ha a lépéshez `target_pos` tartozik, később
  trigger/entitásállapot alapján is. Kézi váltás: F12 előre,
  `accessmod_objective_prev` vissza.
- Korábbi instrukciók visszanézhetők az üzenettörténetből (F10/F11).
- Az automatikus odavezetés célpontja az aktuális lépés
  `target_class` / `target_name` / `target_pos` értéke: instrukció és
  odavezetés együtt működik.
- A 0. mérföldkőben a `hl2/d1_trainstation_01` (a történet eleje) és
  szerkezeti mintaként az `ep1/ep1_citadel_00` kezdő szakaszának lépései
  szerepelnek mintaként, koordináták nélkül, őszintén jelölve; az
  `ep2/` mappa szerkezete kész. Az annotálás a történet sorrendjében
  halad: HL2 → Episode One → Episode Two. A pontosítás az első teszt
  entitásnaplójából történik.

### 17.2 Akadálymentes telepítő és hordozható zip

- Inno Setup telepítő (`installer/accessmod.iss`): szabványos,
  NVDA-val felolvasható varázsló; észleli a Steam telepítését
  (registry), ellenőrzi az egyesített Half-Life 2 telepítést
  (`appmanifest_220.acf` és `common\Half-Life 2` alatt a `hl2`,
  `episodic`, `ep2` mappák) és a Source SDK Base 2013 Singleplayer
  meglétét (`appmanifest_243730.acf` a Steam könyvtárakban), hiány esetén
  magyarul figyelmeztet telepítési útmutatással; a modot a
  `steamapps\sourcemods\hl2_accessmod` mappába másolja; asztali és
  Start menü parancsikont hoz létre; eltávolítót ad. A naplók és
  mentések eltávolítás után megmaradnak (dokumentálva a README-ben).
- Mellette hordozható zip (`tools/package.py`), kézi telepítési
  lépésekkel a README-ben.
- Frissítéskor a telepítő megőrzi a felhasználói beállításokat,
  billentyűprofilt, mentéseket és naplókat, biztonsági másolattal és
  visszaállási lehetőséggel; részletek a 17.8 pontban.
- A telepítő exe a CI-buildben készül; forrásból önmagában nem fut.

### 17.3 Automatikus tűzharc és adaptív segítség

- Kapcsolható, fokozatokban állítható harcsegítség:
  `accessmod_combat_assist` 0=csak bemondás, 1=célzás rásegítés,
  2=teljes automatikus célzás, 3=automatikus tűzharc;
  `accessmod_combat_auto_fire` az automatikus tüzelés külön
  biztonsági kapcsolója (tüzelés csak 2-es/3-as fokozatban, ezzel
  együtt indul). Állítható K billentyűvel, a bemondott menüből és
  konzolban is.
- Működés (váza a 0.5.0-ban, részletek 17.7 pont): célpontválasztás
  prioritással (támadó ellenség, küldetéscél, legközelebbi
  fenyegetés), célra rögzítés T billentyűvel, automatikus tüzelés
  kapcsolhatóan, újratöltés jelzése, találat-, ölés- és
  célpontvesztés-bemondás, életerő-figyelmeztetés. Fegyverváltás
  automatizálása később.
- Adaptív segítség (`accessmod_adaptive_help`): többszöri halál vagy
  elakadás után a mod felajánlja az erősebb segítséget (erősebb
  célzás, lassabb ellenségek, több életerő, végső esetben lépés
  átugrása), de soha nem kényszeríti rá a játékosra.
- A küldetésinstrukciók előre jelzik, ha harc következik (`combat`
  mező), és elmondják, milyen segítség érhető el.
- A 0. mérföldkőben a kapcsolók, a harcjelzés és a célzás váza élnek
  (17.7 pont); az éles működés igazolása a Windows-build utáni
  játékteszt feladata.

### 17.4 A 0. mérföldkő megvalósítási állapota (2026-12-16, 0.6.0)

Elkészült:

- SDK-ellenőrzés a hivatalos Valve repón, rögzített commit:
  `20709ee115380dea9bdab5da70243262d25ae1dd`. Megállapítás: az episodic
  VPC projektek léteznek, de nincsenek bekötve a `projects.vgc`-be, és
  nincs `mod_episodic` modváz; a patch beköti őket, a modvázat mi adjuk.
- Kliens: Tolk dinamikus betöltése a mod `bin` mappájából, SAPI
  tartalék, prioritásos beszédsor, üzenettörténet, magyar betöltési
  bemondás, állapotbemondás (életerő/páncél/fegyver/lőszer),
  H billentyűs gyors életerő-bemondás és alacsony-életerő
  figyelmeztetés (50/30/15 HP küszöb, ismétlésvédelemmel),
  küldetésútmutató kampányonkénti adatbázissal, kampányfelismerés
  pályanév alapján és kampánybemondás pályabetöltéskor, bemondott
  játékválasztó menü váza (F2–F5), harcsegítség-kapcsolók és
  célpont-rögzítés váza (17.7 pont, T/Shift+T/U/K billentyűkkel),
  jelenetjelzés és narráció (17.5 pont, J billentyűs ismétléssel),
  akadálymentes billentyűbeállítás (17.6 pont), verziószám-bemondás
  és frissítésellenőrzés, beállításmegőrző frissítés biztonsági
  mentéssel (17.8 pont).
- Szerver: inicializálás, pályanaplózás, `accessmod_dump_entities`
  entitásnapló (osztály, név, pozíció, életerő, játékospozíció),
  jelenetesemények továbbítása a kliensnek (`AccessModScene` user
  message), célpontjelöltek küldése (`AccessModTargets` user message,
  `accessmod_target_scan` parancsra).
- SDK patch (`src/patches/0001-accessmod-hooks.patch`): episodic
  projektek bekötése, AccessMod fájlok a kliens/szerver projektben,
  `/utf-8` fordítási kapcsoló, init/shutdown/pályabetöltés hookok,
  jelenethookok a `sceneentity.cpp`-ben (`StartPlayback`,
  `OnSceneFinished`, `DispatchStartSpeak`) és az `AccessModScene` user
  message regisztrációja. A patch tiszta SDK fájlokon
  `git apply --check`-kel igazoltan alkalmazható.
- Modváz: `gameinfo.txt` (SteamAppId 243730, AdditionalContentId 220,
  ep2/episodic/hl2 VPK mountolás mindhárom kampányra, kísérleti
  egyesített-telepítés mountolás előkészítve kikapcsolva),
  `cfg/accessmod.cfg` billentyűkkel (F2–F5 menü, H életerő, J jelenet,
  T/U/K célzás),
  küldetésminták (`missions/hl2/d1_trainstation_01.txt` a történet
  elejére, `missions/ep1/ep1_citadel_00.txt` szerkezeti mintaként) és
  jelenetminták (`scenes/hl2/d1_trainstation_01.txt`,
  `scenes/ep1/ep1_citadel_00.txt`), kampánymappa-szerkezet,
  formátumdokumentáció. A mod neve és mappája `hl2_accessmod`
  (korábban Episode One-specifikus név).
- Build: `ci/build-windows.ps1` (SDK + Tolk rögzített commitról,
  VPC, MSBuild Release/Win32, Tolk x86 forrásból JNI nélkül,
  csomagolás, Inno Setup) és `.github/workflows/build.yml`.
- Magyar README telepítési/tesztelési útmutatóval, hibaelhárítással,
  visszajelzési sablonnal.
- Linuxon futtatható ellenőrzések: beszédsor, életerő-figyelő,
  kampányfelismerés és menüállapotgép, jelenet-állapotgép,
  billentyűkiosztás, célpontválasztó és frissítésellenőrzés
  egységteszt, küldetés- és jelenetformátum-teszt
  kampánymappa-ellenőrzéssel.

Nem készült el / nincs igazolva:

- **Windows-build nem futott**: a fejlesztői környezetben nincs
  GitHub-hozzáférés (`gh` nincs bejelentkezve), ezért CI nem indult,
  DLL és telepítő exe még nincs. A workflow és a build szkript
  elkészült, de első futáskor a napló alapján javítás kellhet
  (VPC generálás, projektnevek, DLL kimeneti útvonalak).
- **Játékbeli teszt nem történt**: mindhárom kampány mountolása és
  kezdőpályájának betöltése, a bemondott menü működése, NVDA-bemondás,
  páncélérték, entitásnapló és a jelenetjelzés (G-Man jelenet
  illesztése, beszélőbemondás gyakorisága, odavezetés-szünet) valódi
  Steam-telepítésen igazolandó a felhasználó tesztkörében. A
  jelenetminták illesztése részleges (`match_scene_contains`), a pontos
  entitásnevek/koreografiafájlok a teszt naplójából rögzítendők.
- A `gameinfo.txt` VPK-listája közösségi leírások alapján készült;
  véglegesítése az első teszt naplói alapján történik. Nyitott: elég-e
  az SDK Base tartalma, vagy az egyesített HL2 friss tartalmának
  közvetlen mountolása kell; az Episode Two fejezet-kezdőpályák
  igazolása; a folytatás (`load quick`) viselkedése kampányváltáskor.

Következő lépés: GitHub repó létrehozása és a workflow futtatása
(vagy helyi Windows build Visual Studio 2022-vel), majd a kapott
telepítő/zip tesztelése a README tesztlistája szerint, naplók
visszaküldésével.

### 17.5 Átvezető jelenetek jelzése

Felhasználói követelmény: a játék átvezető jeleneteit (cutscene /
scripted sequence) a mod külön jelezze. A HL2-ben nincsenek klasszikus,
irányítást elvevő cutscene-ek; szkriptelt jelenetek vannak
(choreographed scenes, .vcd koreográfiák), amelyek alatt a játékos
többnyire mozoghat és nézhet körbe, miközben Alyx és mások beszélnek
és cselekszenek (G-Man bevezető, teleport-jelenet, Alyx találkozások,
Episode One/Two jelenetei).

Megvalósítás a 0. mérföldkőben (0.3.0):

- **Érzékelés szerveroldalon:** a `CSceneEntity`
  (`logic_choreographed_scene` / `scripted_scene`) osztály a
  `sceneentity.cpp`-ben él, nyilvános fejléc nélkül, ezért patch-hookok
  kellenek: `StartPlayback` (indulás), `OnSceneFinished` (vége,
  megszakítás jelzésével), `DispatchStartSpeak` (beszédsor: beszélő
  osztálya/neve, hangtoken). Az esemény `AccessModScene` user
  message-ben megy a kliensnek (regisztráció a
  `hl2_usermessages.cpp`-ben, szintén patch).
- **Döntés kliensoldalon:** `shared/scene_monitor.h` motorfüggetlen
  állapotgép: szűrés (instanced egysoros válaszok és idle/background
  koreografiák soha nem jelződnek), bemondási módok
  (`accessmod_scene_announce` 0/1/2, alap: csak adatbázisban ismert
  fontos jelenetek), hurkolódó jelenet ismétlésvédelme,
  beszélőbemondás csak váltáskor és ritkítva, odavezetés- és
  lépésváltás-szünet fontos jelenet alatt
  (`accessmod_scene_pause_guidance`).
- **Narráció:** jelenet elején „Jelenet kezdődik: <cím>. <mi történik>
  Beszél: <ki>. <párbeszéd összefoglalása> <mit tegyen a játékos>",
  végén „Jelenet vége. Új feladat: …" (az adatbázis `after` mezője,
  vagy az aktuális küldetéslépés). Jelenet közben beszélőváltás
  bemondása magyar névvel („Alyx beszél."). J billentyű
  (`accessmod_scene_repeat`) az aktuális/legutóbbi jelenetleírás
  ismétlésére; `accessmod_scene_test` tesztbemondás jelenet nélkül.
- **Jelenetadatbázis:** kampányonként, pályánként
  (`mod/resource/accessmod/scenes/hl2|ep1|ep2/<pályanév>.txt`),
  formátum: `scenes/README.md`. Mezők: cím, leírás, beszélők,
  párbeszéd-összefoglalás (saját magyar szöveg, nem a játék
  feliratszövege), játékosteendő, feladat utána, időtartam, illesztés
  (entitásnév / koreografiafájl / részlet), fontosság.
- **Minták és sorrend:** az annotálás a történet elejével indul:
  `scenes/hl2/d1_trainstation_01.txt` (G-Man bevezetője, Dr. Breen
  üdvözlő beszéde) és `missions/hl2/d1_trainstation_01.txt`
  küldetésminta; az Episode One nyitójelenetei
  (`scenes/ep1/ep1_citadel_00.txt`) szerkezeti mintaként maradnak, az
  EP1/EP2 adatbázis később bővül. Barney és Alyx első jelenetei a
  HL2 annotálás következő pályáin kerülnek be. Az illesztések
  részlegesek és játékbeli igazolásra várnak; minden jelenetesemény
  naplózódik (entitásnév, .vcd fájl, beszélő, hangtoken), ebből
  rögzítjük a pontos értékeket az első teszt után.
- **Későbbi bővítés:** feliratszöveg szó szerinti bemondása a
  hangtoken és a játék saját feliratfájlja alapján (futásidőben
  beolvasva, nem szállítva), jelenet közbeni irányjelzés („nézz
  balra, Alyx ott áll"), jelenet átugrásának felajánlása.

### 17.6 Akadálymentes billentyűbeállítás

Felhasználói követelmény: egyedül, akadálymentesen tudja testreszabni a
játék és a mod billentyűit, fájlszerkesztés és látó segítség nélkül.

Megvalósítás a 0. mérföldkőben (0.4.0):

- **Bemondott billentyűmenü:** F2 → Beállítások → Billentyűbeállítások
  (vagy `accessmod_keys` parancs). A műveletlista magyar névvel és az
  aktuális billentyű bemondásával járható be: mozgás, ugrás, guggolás,
  használat, lövés, másodlagos támadás, újratöltés, zseblámpa, futás,
  lassan járás, nagyítás, fegyverváltás, gyorsmentés/gyorsbetöltés,
  valamint a mod funkciói (menü F2–F5, állapot F6, feladat F7,
  segítség F8, beszédmegállítás F9, üzenettörténet F10/F11,
  lépésváltás F12, életerő H, jelenetismétlés J). A gyorsmentés és
  gyorsbetöltés alapból nincs hozzárendelve, mert a HL2 alapértelmezett
  F6/F9 billentyűit a mod használja; szabad billentyűre tehetők.
- **Rögzítés:** művelet kiválasztása után „Nyomd meg az új billentyűt"
  állapot; a következő billentyű-/egérgomb-leütés rögzül, Escape
  megszakít. Bemondott visszaigazolás minden esetben.
- **Ütközéskezelés:** ha a billentyűt másik művelet használja, a mod
  bemondja, melyik, és döntési szintet nyit: csere (a két művelet
  billentyűt cserél), felülírás (a másik művelet billentyű nélkül
  marad) vagy mégse. A Vissza billentyű a döntési szinten „mégse".
- **NVDA-figyelmeztetés:** Insert (az NVDA alapértelmezett
  módosítóbillentyűje), Caps Lock (választható NVDA-billentyű) és
  Windows billentyű esetén külön figyelmeztetés és megerősítés kell.
  Az NVDA parancsai módosítóval együtt értendők; önálló F-billentyűk
  és betűk általában átjutnak a játékhoz, ezért azokra nincs jelzés.
- **Visszaállítás:** alapértelmezett kiosztás egy menüponttal,
  megerősítéssel (alapból a „Mégse" áll, véletlen visszaállítás ellen).
- **Profil:** a kiosztás a mod `cfg/accessmod_keys.cfg` fájljába
  mentődik `bind` sorokként, induláskor az `accessmod.cfg` után
  töltődik be, így a felhasználó kiosztása érvényesül. Export/import
  (`accessmod_keys_export` / `accessmod_keys_import`, a `cfg` mappában)
  megosztáshoz és biztonsági mentéshez; importnál az ismeretlen sorok
  kimaradnak, duplikált billentyű nem marad. Minta:
  `mod/cfg/accessmod_keys_pelda.cfg`.
- **Logika:** `shared/key_bindings.h` motorfüggetlen állapotgép
  (művelettábla, kiosztás, ütközés/NVDA-döntés, cfg-szerializálás és
  -értelmezés, magyar billentyűnevek), `tests/test_key_bindings.cpp`
  egységtesztekkel; a bemondott menü (`shared/spoken_menu.h`) új
  szintjei: billentyűlista, visszaállítás-megerősítés, ütközés- és
  NVDA-döntés.

Kutatás a Source input rendszerről (SDK 2013, rögzített commit):

- **Rögzítés:** az `IInputSystem` (`public/inputsystem/iinputsystem.h`,
  globális `g_pInputSystem`, `tier2/tier2.h`) képkockánként
  lekérdezhető: `GetButtonPressedTick(ButtonCode_t)` +
  `GetPollTick()` adja meg, melyik billentyűt nyomták le a rögzítés
  kezdete után; `ButtonCodeToString` / `StringToButtonCode` fordít a
  bind-nevek és ButtonCode-ok között. A kliens a KEY_FIRST+1..MOUSE_LAST
  tartományt figyeli, így egérgomb és görgő is rögzíthető.
- **Aktuális kötések:** `IGameUIFuncs` (`public/IGameUIFuncs.h`,
  `gameuifuncs` a kliensben): `GetButtonCodeForBind(parancs)` és
  `GetBindingForButtonCode(code)`. Ha még nincs felhasználói profil,
  ebből olvassuk ki a játékbillentyűket, hogy a menü a valóságot
  mutassa akkor is, ha a felhasználó a játék saját beállításaiban
  állított át valamit.
- **Érvényesítés:** `bind "BILLENTYŰ" "parancs"` és `unbind "BILLENTYŰ"`
  konzolparancsokkal, a motor saját kötésrendszerén keresztül.

Nyitott bizonytalanságok (Windows-build és játékteszt igazolja):

- A rögzítés alatt a lenyomott billentyű eredeti kötése is lefuthat
  (pl. H rögzítésekor az életerő-bemondás is megszólal), mert a
  képkockánkénti lekérdezés nem tudja elnyelni a leütést a motor elől.
  A menübillentyűk parancsait rögzítés alatt elnyomjuk, de a játék
  saját kötéseit nem; ha zavaró, később input-hook kellhet.
- A `GetButtonCodeForBind` viselkedése több szavas parancsokra
  (`impulse 100`, `save quick`) és a `+` előtagos parancsokra
  játékban igazolandó; hibás visszaadásnál az alapértelmezett érték
  marad a menüben.
- A motor kilépéskor `config.cfg`-be mentheti a kötéseket
  (`host_writeconfig`); a mi profilunk induláskor ezután érvényesül,
  de a két rendszer együttélését tesztelni kell, különösen ha a
  felhasználó a játék saját billentyűbeállítását is használja.
- A `cfg` mappa írhatósága a `sourcemods` telepítésben jellemzően adott,
  de védett Steam-mappa esetén a profilmentés sikertelen lehet; ezt a
  mod bemondja és naplózza.
- Magyar billentyűzetkiosztáson egyes jelek (pl. ő, ű) Source-neve és
  bemondása játékban ellenőrizendő; ismeretlen név esetén a nyers
  billentyűnév mondódik be.

### 17.7 Célpont-rögzítés és célzás billentyűparanccsal

Felhasználói követelmény: legyen billentyűparancs a célzásra.

Megvalósítás a 0. mérföldkőben (0.5.0):

- **Billentyűk:** **T** célpont rögzítése / következő célpont,
  **Shift+T** előző célpont (a parancs az `IInputSystem`-mel érzékeli
  a Shiftet), **U** célpont elengedése, **K** harcsegítség
  fokozatának váltása. A T a HL2 alapkiosztásában legfeljebb a
  logófújást (spray, `impulse 201`) írja felül, ami egyjátékos
  módban nem játékfunkció; a mod meglévő kiosztásával nem ütközik.
  Külön paranccsal is elérhető minden művelet
  (`accessmod_target`, `accessmod_target_next`,
  `accessmod_target_prev`, `accessmod_target_release`,
  `accessmod_combat_mode`), és mindegyik szerepel a bemondott
  billentyűbeállító menüben, átköthető módon (az előző célpontnak
  alapból nincs külön billentyűje a Shift+T miatt, de adható neki).
  A kétszeri gyors nyomásos elengedést szándékosan nem használjuk:
  ütközne a gyors célpontléptetéssel, ezért az elengedés külön
  billentyű (U).
- **Bemondás:** rögzítéskor név/típus, távolság méterben, irány a
  nézési irányhoz képest (előtted / előtted jobbra / jobbra /
  mögötted stb.), életerő, sorszám a listában, támadás- és
  küldetéscél-jelölés: „Célpont rögzítve: zombine, 8 méter, előtted
  jobbra, életerő 65. (1/3)". Találatkor „Találat: …, életerő …"
  (`accessmod_target_announce_hits` kapcsolóval), öléskor „Célpont
  meghalt: …", eltűnés/rálátás-vesztéskor „Célpont elveszett: …".
  Újratöltés-jelzés harc közben: üres tár, újratöltés indulása és
  kész állapota, mindegyik egyszer, ismétlésvédelemmel.
- **Prioritás:** előbb a játékost jelenleg támadó ellenség
  (szerveroldalon `CAI_BaseNPC::GetEnemy()`), utána az aktuális
  küldetéslépés célja (`target_class`/`target_name` illesztés
  kliensoldalon), majd a legközelebbi fenyegetés; a kevés
  életerejű célpont enyhe előnyt kap. Barátok (Alyx, Barney,
  civilek és minden `D_LI` viszonyú karakter) soha nem kerülnek
  célpontlistába — szerver- és kliensoldalon is szűrve. Csak
  látható (rálátással rendelkező) ellenség rögzíthető.
- **Fokozatok** (`accessmod_combat_assist`, K billentyűvel és
  menüből is váltható, bemondva): 0 csak bemondás; 1 célzás
  rásegítés (a nézés simítva a célpont felé fordul, a játékos lő);
  2 teljes automatikus célzás (a nézés a célpont testközepén
  marad); 3 automatikus tűzharc. A tüzelés biztonsági okból külön
  kapcsolót is igényel (`accessmod_combat_auto_fire`): csak 2-es
  vagy 3-as fokozatban, látható célpontra, legfeljebb 5 fok
  szöghibával, töltött tárral indul, és célpontvesztéskor,
  elengedéskor, fokozatváltáskor azonnal leáll (`-attack`).
- **Technikai váz:** szerveroldalon `accessmod_target_scan` parancs
  gyűjti az ellenséges harci karaktereket (`gEntList`,
  `CBaseCombatCharacter`, viszony `IRelationType`, rálátás
  `FVisible`, támadás `GetEnemy`), és `AccessModTargets` user
  message-ben küldi a kliensnek (osztály, név, életerő, távolság,
  irány, pozíció, jelzők; legfeljebb 32, legközelebbiek). A kliens
  rögzített célpontnál negyedmásodpercenként frissít. A választás,
  prioritás, bemondásszöveg, célzási döntés és újratöltés-figyelés
  motorfüggetlen logika (`shared/targeting.h`,
  `tests/test_targeting.cpp` egységtesztekkel). A nézés fordítása
  képkockánként `engine->SetViewAngles` hívással történik a
  célpont testközepére számított irányba.
- **Beállítások:** `accessmod_target_range` (hatótávolság méterben,
  alap 60), `accessmod_target_announce_hits`.

Nyitott bizonytalanságok (Windows-build és játékteszt igazolja):

- A kliensoldali `accessmod_target_scan` parancs eljutása a
  szerverhez egyjátékos (listen server) módban: a `FCVAR_GAMEDLL`
  parancsok konzolból működnek, de a `ClientCmd`-út igazolandó; ha
  nem jut át, szerveroldali képkockánkénti küldés vagy
  `CUserCmd`-alapú kérés kell.
- A nézésvezérlés `SetViewAngles`-szel képkockánként: a
  predikcióval és az egérmozgással való együttélés, a rásegítés
  simításának érzete és a teljes automatikus ráállás stabilitása
  élesben hangolandó. A végleges megoldás valószínűleg a
  `CUserCmd.viewangles` felülírása `CreateMove` hookban (patch),
  ami az odavezetéssel közös mozgásvezérlés alapja is lesz.
- A rálátás `FVisible` (MASK_BLOCKLOS raycast) költsége és
  pontossága sok ellenségnél, vékony fedezékeknél és a célpont
  testközepére számított célzás találati aránya fegyverenként
  (szórás, lövedéksebesség, mozgó célpont előretartása) később
  finomítandó; fejre célzás egyelőre nincs.
- A Shift+T közben a futás (`+speed`) is aktiválódik, mert a Shift
  a futás billentyűje; ha ez zavaró, az előző célpont külön
  billentyűre tehető a menüben, vagy a futás átköthető.
- Az automatikus tüzelés `+attack`/`-attack` konzolparancsokkal
  történik; fegyverváltás, gravitációs fegyver és másodlagos
  támadás kezelése, valamint a zombine gránátjának külön
  figyelmeztetése későbbi finomítás.

### 17.8 Frissítési folyamat

Felhasználói kérdés: hogyan fog frissíteni? Követelmény: a frissítés
ne vesszen el beállítást, billentyűprofilt, mentést vagy naplót,
lehessen visszaállni az előző verzióra, és a frissítés soha ne
történjen meg a felhasználó jóváhagyása nélkül.

Megvalósítás a 0. mérföldkőben (0.6.0):

- **Verziószám egy helyen:** `ACCESSMOD_VERSION` a
  `shared/version.h`-ban; a telepítő, a csomagoló és a CI ugyanazt a
  számot kapja paraméterként. A mod induláskor naplózza és bemondja
  („AccessMod 0.6.0 betöltve"), a bemondott menü címében szerepel, és
  az `accessmod_version` parancs is bemondja, így hibajelentéshez
  mindig megadható. A telepített verziót az
  `accessmod_version.txt` fájl is rögzíti a mod gyökerében; a
  telepítő frissítéskor ebből (vagy a Windows eltávolítási
  bejegyzéséből) olvassa ki a korábbi verziót.
- **Telepítő frissítési logikája** (`installer/accessmod.iss`):
  korábbi telepítés észlelésekor magyar tájékoztató jóváhagyással
  (frissítés / újratelepítés / visszaállás régebbi verzióra külön
  figyelmeztetéssel). Telepítés előtt (`PrepareToInstall`)
  biztonsági másolat készül a felhasználói adatokról a
  `backup\pre-<régi verzió>-<dátum>` mappába: teljes `cfg` mappa
  (billentyűprofil, saját beállítások, motor config), `save`
  mentések, `*.log` naplók, verziófájl, `MENTES_INFO.txt` és
  `backup\LAST_BACKUP.txt` jelöléssel. Ha a biztonsági mentés nem
  sikerül, a telepítés el sem indul, a meglévő telepítés érintetlen.
  A programfájlok felülíródnak, de a felhasználói fájlok nem
  (`[Files]` kizárások; `cfg\accessmod.cfg` csak
  `onlyifdoesntexist` módban kerül be), telepítés után a hiányzó
  felhasználói fájlok a mentésből pótlódnak. Eltávolításkor a
  felhasználói adatok és a biztonsági másolatok megmaradnak.
- **Visszaállás:** a régi telepítő újrafuttatása (figyelmeztetéssel
  és jóváhagyással, újabb biztonsági mentéssel), vagy a
  `backup\pre-...` mappából a `cfg`/`save` fájlok visszamásolása.
  Lépések a README „Frissítés" fejezetében.
- **Hordozható zip:** a csomagoló (`tools/package.py`) kizárja a
  felhasználói adatokat a zipből (billentyűprofil, config, mentések,
  naplók, backup), így felülíró másolásnál azok megmaradnak; a
  `cfg\accessmod.cfg` felülírására a README külön figyelmeztet, és
  előzetes biztonsági másolatot javasol.
- **Frissítésellenőrzés, óvatosan:** kapcsolható
  (`accessmod_update_check`, alapból be), de csak bemondott
  értesítést ad, automatikus letöltés/telepítés nincs. A közzétett
  verziófájl (`accessmod_latest_version.txt`: `version=`, `url=`,
  `notes_hu=`) GitHub release assetként jelenik meg; a build és a
  csomagoló előállítja a `dist` mappába, a workflow artifactként is
  feltölti. M0-ban a mod a `cfg` mappába letöltött fájlt hasonlítja
  össze helyben a futó verzióval (motorfüggetlen logika:
  `shared/version.h`, `tests/test_update_check.cpp` tesztekkel);
  fájl/internet nélkül csendben kihagyja az ellenőrzést, ugyanarról
  a verzióról nem szól újra. Kézi ellenőrzés: F2 → Beállítások →
  „Verzió és frissítés ellenőrzése" vagy
  `accessmod_update_check_now` parancs; ilyenkor a naprakész állapot
  is bemondásra kerül. A hálózati letöltés automatizálása (a Source
  kliensben nincs kész HTTP-kliens) későbbi mérföldkő, ugyanezzel a
  döntési logikával és jóváhagyásos elvvel. A verziófájl URL-jében a
  GitHub tulajdonos/repó név a repó létrejötte után véglegesítendő
  (`tools/package.py`: `LATEST_VERSION_URL`).

Nyitott bizonytalanságok (Windows-build és játékteszt igazolja):

- Az Inno Setup frissítési logika (korábbi telepítés észlelése,
  `PrepareToInstall` biztonsági mentés, fájlkizárások, visszaállás)
  csak forrás szinten készült; telepítő exe még nem fordult, éles
  frissítési próba (0.5.0 → 0.6.0, beállítások és mentések
  ellenőrzésével) a CI-build után kell.
- Az `FCVAR_ARCHIVE` convarok tényleges tárolási helye (motor
  `cfg\config.cfg`) játékban igazolandó; a biztonsági mentés a
  teljes `cfg` mappát menti, így mindkét eset lefedett.
- A frissítésellenőrzés hálózati része (verziófájl letöltése a
  GitHub release-ről) még nincs megvalósítva; M0-ban a fájl kézi
  letöltése után működik a helyi összehasonlítás és értesítés.

### 17.9 Objektumszkenner és automatikus odavezetés váza (2026-12-16, 0.7.0)

Éjszakai fejlesztés forrás szinten (GitHub-repó és Windows-build még
nincs, ezért minden játékbeli működés igazolásra vár):

- **Objektumszkenner** (`shared/scanner.h`, Linux-tesztekkel):
  kategóriák — küldetéscél, veszélyek (robbanó hordó modell alapján,
  lövegtorony, gördülő akna), ellenségek, társak (Alyx, Barney,
  civilek), ajtók, használható tárgyak (kapcsolók, töltőállomások,
  létra, jármű), felvehető tárgyak (életerő, lőszer, fegyver).
  Magyar névszótár az entitásosztályokra (NPC-knél a célzás szótárát
  újrahasználva, hogy ugyanaz a szereplő mindenhol ugyanúgy
  hangozzon), ismeretlen osztályra azonosítható tartalék név.
  Bemondás távolsággal (méter), iránnyal (8 irány + óralap) és
  jelentős magasságkülönbséggel („fölötted/alattad X méterrel");
  támadó ellenség és fal mögötti objektum külön jelölve.
  Billentyűk: **V** környezet áttekintése kategóriánként (darabszám +
  legközelebbi), **Shift+V** következő objektum körbejárása,
  **N** kategóriaszűrő váltása. Indoklás: a V egyjátékos módban nem
  alapfunkció (többjátékosban `+moveup` nézőmozgás), az N a HL2
  alapkiosztásában szabad, egyik sem ütközik a meglévő 36 művelettel
  és az NVDA billentyűivel. A szkenner műveletei (következő/előző
  külön paranccsal is) bekerültek a billentyűbeállító menübe.
  Szerveroldali entitásgyűjtés a célzás pillanatkép-mintájára
  (`AccessModScan` user message, `accessmod_scan_request` parancs),
  kliensoldali bemondás prioritásos beszédsorral és ismétlésvédelemmel
  (ugyanaz az áttekintés rövid időn belül nem szól újra magától).
  Beállítások: `accessmod_scan_range`, `accessmod_scan_clock`.
- **Automatikus odavezetés váza** (`shared/navigation.h`,
  Linux-tesztekkel): A* útvonaltervezés node-gráfon (mintagráf-teszt,
  kizárt node-os újratervezéssel), waypoint-gráf építése pontokból
  (küldetéslépések `target_pos` pontjai, diagnosztikai napló),
  mozgásvezérlő állapotgép (haladás, ajtó/lift/létra állapotok,
  lépcsős elakadás-helyreállítás: megállás → oldalazás → ugrás →
  újratervezés, jelenet alatti szünet, haladásbemondás
  ismétlésvédelemmel).
  - Node-graph megközelítés: a `.ain` fájl közvetlen parszolása
    bizonytalan (verziófüggő, dokumentálatlan formátum), ezért a mod
    nem parszolja; csak diagnosztikai fejlécellenőrzést naplóz
    (`ParseAinHeader`). Az elsődleges terv a motorba betöltött AI
    hálózat (`CAI_Network`) szerveroldali olvasása — a pontos SDK
    API a Windows-buildkor igazolandó, a szerverkódban kikapcsolt
    vázként jelölve. Aktív tartalék: waypoint-gráf a pálya
    entitásaiból (`info_node` pontok, ha a motor nem távolította el
    őket, ajtók, létrák, liftek, használható tárgyak), látóvonal-
    ellenőrzéssel (trace) és A* kereséssel; útvonal híján egyenes
    vonalú („beacon") vezetés elakadás-kezeléssel.
  - Mozgásvezérlés: a végleges terv CreateMove hook + CUserCmd-írás
    (6.2 pont); a vázban a döntéslogika motorfüggetlen, a kliens
    SetViewAngles + `+forward`/`+moveleft`/`+moveright`/`+jump`/
    `+use` parancsokkal hajtja végre, mint a célzásnál.
  - Kapcsolódás: **G** indítja/leállítja az odavezetést az aktuális
    küldetéslépés céljához (`target_pos`, vagy `target_class`/
    `target_name` alapján a szkenner pillanatképéből), ennek híján a
    szkennerben kiválasztott objektumhoz. A G többjátékosban a
    fegyvereldobást (`dropprimary`) írja felül, egyjátékosban nem
    játékfunkció; átköthető a menüben (összesen 42 művelet).
    Bemondások: indulás, útvonal hossza, ajtó/lift/létra, elakadás,
    jelenet alatti szünet és folytatás, megérkezés. Mozgásbillentyű
    lenyomása azonnal megállítja az odavezetést.
    Beállítás: `accessmod_nav_progress_interval`.

Nyitott bizonytalanságok (Windows-build és játékteszt igazolja):

- Szkenner: az entitásgyűjtés SDK API-jai (`GetModelName`,
  `GetOwnerEntity`, `FVisible` nem NPC entitásra), a user message
  mérete 48 objektumnál, a robbanó hordó modellnév-illesztése és a
  „fal mögött" jelzés pontossága.
- Odavezetés: az AI node-graph szerveroldali olvasásának pontos API-ja
  (`ai_network.h`), az `info_node` entitások elérhetősége futásidőben,
  a trace (`UTIL_TraceLine`) viselkedése waypoint-éleken, a
  konzolparancsos mozgásvezérlés együttműködése a felhasználó saját
  billentyűivel (a `-forward` elengedheti a kézzel tartott mozgást —
  CreateMove-ra váltáskor ez megszűnik), ajtó/lift/létra időzítések,
  elakadás-küszöbök hangolása valós pályákon.
- A küldetéslépések többségéhez még nincs `target_pos`/célentitás
  annotálva; az odavezetés éles használata a lépésadatbázis
  koordinátázásával együtt válik teljessé (első teszt entitásnaplója).


### 17.10 Éjszakai tartalombővítés (2026-12-16)

A `zolee3633/hl2-accessmod` repó még nem jött létre (a felhasználó
reggeli lépése), ezért a Windows-build továbbra is várat magára.
Közben a HL2 küldetés- és jelenetadatbázisa bővült: a Point
Insertion fejezet teljes íve és az A Red Letter Day eleje annotálva
van (`d1_trainstation_01`–`05`, összesen 21 küldetéslépés és
11 jelenetleírás, saját magyar megfogalmazásban). Az 01-es pálya
Barney kihallgatószobájával és a raktári ablakkal egészült ki.
Minden lépés és jelenet koordináták/pontos entitásnevek nélkül,
részleges illesztéssel készült, és játékbeli igazolásra vár: az első
teszt entitás- és jelenetnaplója alapján rögzítjük a pontos
`target_pos` / `target_name` / `match_entity` értékeket.
