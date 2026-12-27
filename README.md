# Half-Life 2 — AccessMod

GTA Access-stílusú akadálymentesítő mod a Half-Life 2 egyesített
Steam-kiadásához. A 20. évfordulós frissítés óta egyetlen játékból
választható a Half-Life 2, az Episode One és az Episode Two; az
AccessMod is **egyetlen modként szolgálja ki mindhárom kampányt**,
bemondott játékválasztó menüvel. Képernyőolvasós magyar beszéd
(NVDA + Tolk), küldetésútmutató magyar instrukciókkal, átvezető
jelenetek külön jelzése narrációval, objektumszkenner és automatikus
odavezetés váza, kapcsolható automatikus tűzharc.
Az annotálás a történet elejével indul: előbb a Half-Life 2 kampánya
készül pályáról pályára, utána az Episode One, végül az Episode Two.

## A 0. mérföldkő állapota — őszintén

Ez a csomag a **0. mérföldkő forráscsomagja**. A kód, a modváz, a
küldetésútmutató mintája, az akadálymentes telepítő szkriptje és a
GitHub Actions build-workflow elkészült, de a Windows DLL-eket még
**nem fordította le senki**, és a mod **még nem futott valódi játékban**:
a fejlesztői környezet Linux, GitHub-hozzáférés nélkül, HL2-licenc és
Windows tesztgép nélkül készült. A következő lépés egy CI-build
(GitHub Actions, `windows-latest`), majd a te tesztköröd a saját
Steam-telepítéseden. Amíg a build nem futott le, nincs kész telepítő
és nincs kész hordozható zip — csak ez a buildelhető forrás.

Amit a 0. mérföldkő tudni fog, ha a build és az első teszt sikerül:

- A mod `sourcemods` modként töltődik be a Source SDK Base 2013
  Singleplayer motoron (a saját DLL csak így töltődik be; az egyesített
  HL2 önmagában nem ad mod-DLL felületet), mindhárom kampány tartalmát
  (hl2 + episodic + ep2) mountolva. Játékfájlokat a mod nem tartalmaz
  és nem terjeszt.
- **Bemondott saját menü (F2):** Folytatás / Játékválasztás
  (Half-Life 2, Episode One, Episode Two) / Beállítások / Kilépés;
  kampányonként új játék, fejezetválasztás és folytatás. F3 következő
  elem, F4 kiválasztás, F5 vissza. A menübillentyűket a mod
  képkockánként is figyeli, így a menü a játék főmenüjében is
  megnyitható és kezelhető, ahol a bindelt parancsok nem jutnak el a
  klienshez. Induláskor a menü a betöltési üzenet után automatikusan
  megnyílik és bemondódik, így az új játék választásához nem kell
  F2-t nyomni: fel/le nyíl vagy F3 léptet, Enter vagy F4 választ,
  Escape vagy F5 vissza. A kampányt a mod a pályanév
  előtagjából is felismeri (HL2: `d1_`/`d2_`/`d3_`, Episode One:
  `ep1_`, Episode Two: `ep2_`), és pályabetöltéskor bemondja.
- Induláskor az NVDA magyarul bemondja a verziószámot is: „AccessMod
  0.9.3 betöltve”, és azt is, melyik képernyőolvasót észlelte. Ha nincs
  képernyőolvasó, SAPI tartalékhang szólal meg. A verziószám a
  bemondott menü címében és az `accessmod_version` paranccsal is
  lekérdezhető, hibajelentéshez ezt add meg.
- **Frissítés beállítások elvesztése nélkül.** A telepítő észleli a
  korábbi telepítést és a verzióját, frissítés előtt biztonsági
  másolatot készít a billentyűprofilról, beállításokról, mentésekről
  és naplókról a mod `backup` mappájába, és a felhasználói fájlokat
  nem írja felül. Így vissza is lehet állni az előző verzióra.
  Frissítésellenőrzés is van: csak bemondott értesítést ad új
  verzióról, a frissítés soha nem történik meg magától és a
  jóváhagyásod nélkül. Részletek a „Frissítés” fejezetben.
- Mindhárom kampány kezdőpályája indítható a menüből
  (`d1_trainstation_01`, `ep1_citadel_00`, `ep2_outland_01`). A HL2
  kampánypályák az egyesített Half-Life 2 telepítésből mountolódnak
  (az SDK Base tartalmában nincsenek meg), ezért a Half-Life 2-nek és
  az SDK Base-nek ugyanabban a Steam könyvtárban kell lennie. Ha egy
  pálya nem töltődik be, a mod bemondja a hibát és visszatér a
  menübe, nem marad csendben a főmenüben;
  pályabetöltéskor kampány, pályanév és az első küldetésfeladat
  bemondása, ahol már van útmutató.
- Állapotbemondás: életerő, páncél, fegyver és tárban lévő lőszer.
- Gyors életerő-bemondás a **H** billentyűvel („Életerő: 73, páncél: 40.”),
  és automatikus figyelmeztetés alacsony életerőnél: 50, 30 és 15 HP
  küszöbnél bemondja az életerőt és a páncélt. Nem ismétel folyamatosan:
  ugyanazon a szinten csak jelentős (alapból 10 HP) további csökkenéskor
  szól újra, gyógyuláskor a figyelmeztetési szint visszaáll. A küszöbök
  konzolparancsokkal állíthatók (lásd lent).
- Küldetésútmutató a Half-Life 2 első fejezetére és a második
  fejezet elejére (`d1_trainstation_01`–`05`: érkezés City 17-be,
  Barney, a dobozos rendőr, a lakóházi razzia, a tetők, Alyx
  mentése, Kleiner laborja és a teleport), valamint szerkezeti
  mintaként az Episode One kezdő szakaszára (`ep1_citadel_00`):
  feladatismétlés, fokozatos segítség (általános cél → konkrét
  irány/művelet → lépésről lépésre), kézi lépésváltás, üzenettörténet.
  A lépések koordináták nélkül készültek, játékbeli igazolásra várnak.
- **Átvezető jelenetek külön jelzése.** A HL2-ben nincsenek klasszikus,
  irányítást elvevő cutscene-ek; szkriptelt jelenetek vannak, amelyek
  alatt mozoghatsz és nézhetsz körbe, miközben Alyx és mások beszélnek.
  A mod ezeket jelzi: „Jelenet kezdődik: …", mi történik, ki beszél, mit
  tegyél közben, majd „Jelenet vége. Új feladat: …". Jelenet közben a
  beszélő váltását is bemondja („Alyx beszél."), az automatikus
  odavezetés és lépésváltás pedig szünetel a jelenet alatt. A **J**
  billentyű megismétli az aktuális vagy legutóbbi jelenetleírást.
  Leírások a HL2 elejére: G-Man bevezetője, Breen beszédei, Barney,
  a dobozos rendőr, a lakóházi razzia, Alyx mentése, Kleiner laborja
  és a félresikerült teleport; az Episode One nyitójelenetei
  szerkezeti mintaként. A jelenetek
  illesztése egyelőre részleges; a pontos entitásneveket az első teszt
  naplójából rögzítjük, addig minden jelenetesemény naplózódik.
- **Akadálymentes billentyűbeállítás.** A játék és a mod minden fontos
  billentyűje testreszabható egyedül, bemondott menüből: F2 → Beállítások
  → Billentyűbeállítások (vagy `accessmod_keys` parancs). A lista magyar
  műveletnevekkel és az aktuális billentyű bemondásával járható be
  (mozgás, ugrás, guggolás, használat, lövés, fegyverváltás, újratöltés,
  zseblámpa, futás, gyorsmentés, valamint a mod funkciói: menü F2–F5,
  állapot F6, feladat F7, segítség F8, életerő H, jelenetismétlés J,
  célpont-rögzítés T, elengedés U, harcsegítség-fokozat K stb.). Műveletet kiválasztva a mod azt mondja: „Nyomd meg az új
  billentyűt" — a következő leütés rögzül (Escape: megszakítás). Ha a
  billentyűt már másik művelet használja, figyelmeztet, és választhatsz:
  csere, felülírás vagy mégse. NVDA-módosítóbillentyűre (Insert, Caps
  Lock) külön figyelmeztet. Az alapértelmezett kiosztás egy menüponttal,
  megerősítéssel visszaállítható. A kiosztás a `cfg/accessmod_keys.cfg`
  profilba mentődik, induláskor betöltődik, és exportálható/importálható
  (`accessmod_keys_export`, `accessmod_keys_import`), így megosztható és
  biztonsági menthető. Minta: `cfg/accessmod_keys_pelda.cfg`.
- **Célpont-rögzítés billentyűparanccsal.** A **T** billentyű rögzíti a
  legfontosabb látható ellenséget és bemondja: név/típus, távolság,
  irány és életerő (pl. „Célpont rögzítve: zombine, 8 méter, előtted
  jobbra, életerő 65.”). Ismételt T a következő, **Shift+T** az előző
  célpont, **U** az elengedés, **K** a harcsegítség fokozatának
  váltása. A sorrend: előbb a téged támadó ellenség, utána a
  küldetéscél, majd a legközelebbi fenyegetés. Barátok (Alyx, Barney,
  civilek) soha nem kerülnek célpontlistába. Találat, ölés,
  célpontvesztés és újratöltés is bemondva. A fokozatok: 0 csak
  bemondás, 1 célzás rásegítés (a nézés a célpont felé fordul, te
  lősz), 2 teljes automatikus célzás, 3 automatikus tűzharc — a
  tüzelés biztonsági okból külön kapcsolót is igényel
  (`accessmod_combat_auto_fire 1`). A célzás műveletei a bemondott
  billentyűbeállító menüben átköthetők. A T a HL2-ben legfeljebb a
  logófújást (spray) írja felül, ami egyjátékos módban nem
  játékfunkció. A nézésvezérlés és a rálátás-ellenőrzés játékbeli
  igazolásra vár (Windows-build után).
- **Objektumszkenner.** A **V** billentyű áttekintést mond a
  környezetről kategóriánként: küldetéscél, veszélyek (robbanó hordó,
  lövegtorony), ellenségek, társak (Alyx, Barney, civilek), ajtók,
  használható tárgyak (kapcsolók, töltőállomások), felvehető tárgyak
  (életerő, lőszer, fegyver) — kategóriánként darabszámmal és a
  legközelebbi elemmel. **Shift+V** a következő objektumra lép
  körbejárva, **N** a kategóriaszűrőt váltja (minden / küldetéscél /
  veszélyek / ellenségek / társak / ajtók / használható / felvehető).
  Minden bemondás magyar névvel, távolsággal méterben, iránnyal
  (előtted, előtted jobbra, balra, mögötted stb. és óralap szerint,
  pl. „2 óra irányban"), jelentős magasságkülönbségnél azzal is
  („fölötted 2 méterrel"). Ismeretlen entitásosztályra értelmes
  tartalék név hangzik el, hogy a naplóból azonosítható legyen.
  A szkenner műveletei a billentyűbeállító menüben átköthetők.
- **Automatikus odavezetés (0.9.3).** A **G** billentyű elindítja vagy
  leállítja az odavezetést az aktuális küldetéslépés céljához, és
  minden esetben bemondott visszajelzést ad: indulás a céllal és a
  távolsággal, vagy a pontos ok, ha nem indulhat. A cél feloldása:
  célentitás (Alyx, Barney, fegyver, HEV ruha), ennek híján a pálya
  kijárata vagy a következő szakasz landmarkja, így a korai HL2
  lépéseknél is van valós cél. A szerver a motor betöltött AI
  node-graphján tervez útvonalat A* kereséssel (ajtó-útpontokkal,
  útvonal-egyszerűsítéssel); tartalékként ajtó-/használható-entitás
  gráf, végső esetben egyenes vonalú vezetés elakadás-kezeléssel.
  Követési lépéseknél (pl. Alyx az Episode One-ban) a cél mozgását
  követi: időközönként újratervez, a társ mellett várakozik, és
  továbbinduláskor folytatja. Bemondások: indulás, útvonal hossza,
  haladás 10 másodpercenként, ajtó/lift/létra, elakadás és
  helyreállítás (megállás és ajtóhasználat-próba, oldalazás, ugrás,
  újratervezés, végül bemondott hiba), megérkezés. Jelenet alatt a
  mozgás szünetel, a jelenet végén folytatódik; jelenet alatt nyomott
  G is bemondja ezt. Mozgásbillentyű lenyomása azonnal megállítja.
  A cél közelében a karakter lassít. A mozgásvezérlés CreateMove
  hookkal történik: a mod közvetlenül a CUserCmd gombjait és
  mozgásmezőit írja (a korábbi +forward konzolparancsos út nem
  indította el megbízhatóan a karaktert). Ha az útvonal 3
  másodpercen belül nem érkezik meg, egyenes vonalú tartalék
  vezetés indul, bemondással. Megérkezéskor a mod felderíti és
  bemondja a következő küldetéspontot; a G újraindításával a lánc
  folytatható.
- **Célfeloldás és akciósegítség (0.9.3).** A G célkeresése teljes
  pályás, távolságkorlát nélkül: név, név-minta (* joker), osztály és
  alias (ladder, crate, door), akció-kategória, pályakijárat, landmark,
  előrefelé eső ajtó sorrendben; bemondja, milyen célt talált és miért,
  sikertelenségnél a legközelebbi jelölteket. Az **I** billentyű
  (vagy Shift+B) diagnosztikát mond: közeli entitások és a célfeloldás
  eredménye. A **B** billentyű kontextus-akció: a feladat rész-lépéseit
  hajtja végre bemondással (odavezetés, használat, ugrás ládára,
  leugrás, létra, tárgy megfogása); B újranyomása a következő
  rész-lépésre ugrik, G leállítja. A HL2 nyitó szakasz puzzle lépéseihez
  szkriptelt sor tartozik (raktár/ablak, sikátor/kerítés, deszkák,
  ablak, HEV ruha), máshol általános sor készül az akció típusából.
- **Akadály-bemondás (0.9.3).** Az **O** billentyű megmondja, mi van
  előtted: fal, láda, kerítés, korlát, kapu, ajtó, NPC, távolsággal
  és azzal, merre szabadabb az út. Odavezetés és akciósegítség
  közben magától bemondja a közeli akadályokat, külön billentyű
  nélkül (spamvédelemmel), és ha
  nekimegy valaminek, bemondja: „Nekiütköztél: láda. Szabad út
  balra.” A szkenner új **akadályok** kategóriája a ládákat,
  hordókat, kerítéseket és falrészeket is bemondja magyar névvel.
- **Parancsútvonal, szkenner és kiválasztott cél (0.9.4).** A kliens
  a szerverparancsokat (szkenner, útvonal, célfeloldás, akadály,
  diagnosztika) mostantól a motor ServerCmd útvonalán küldi, és a
  szerverparancsok kliens által végrehajtható jelölést kaptak: a
  korábbi úton a szerver eldobhatta őket, ezért a szkenner válasza
  és az útvonal elakadhatott. A **V** szkenner kliensoldalon is
  gyűjt a kliens entitáslistából, így mindig van eredmény; üres
  esetben bemondja az okot a nyers entitásszámmal. Az áttekintésben
  az **emberek** kiemelt csoportban szerepelnek elöl: civilek,
  rendőrök, Alyx, Barney, Kleiner névvel, iránnyal és távolsággal.
  **Shift+V** kiválaszt egy objektumot: **G** odavezet hozzá
  (embernél követéssel, helyzetbemondással), **B** odavezet és
  végrehajtja a hozzá tartozó akciót (embernél követés/megállás
  előtte, tárgynál felvétel/használat). A V áttekintés törli a
  kiválasztást, utána G/B újra a küldetéscélt használja. A **B**
  minden esetben elindul bemondással, vagy pontosan kimondja, miért
  nem indulhat; ha a szerver útvonalválasza 3 másodpercen belül nem
  érkezik meg, kliensoldali célkereséssel folytatja. Alyx
  követése B-vel és G-vel is dinamikus: újratervez, mellette
  várakozik, és bemondja, hol van Alyx.
- **Vasútállomás-kijutás (0.9.9).** A vonat -> peron -> csarnok ->
  ellenőrzés lánc rögzített célpontokra vezet (nem mozgó utas-
  entitásra, ami újratervezéskor célt váltott). Az útvonal-
  egyszerűsítés játékosméretű hull-trace-szel és kanyarvédelemmel
  dolgozik, rálátás nélküli node-bekötés nem vezet falon át.
  Bolyongás-észlelés: ha a hátralévő távolság nem csökken, bemondott
  újratervezés, végül bemondott leállás; elakadáskor hátralépés,
  oldalazás és ugrás, oldalirányú korrekcióval.
- **Auditjavítások (0.9.8).** Az automission kapcsolója megmarad
  újraindítás után (a cfg nem állítja vissza), a szkenner/célzás
  iránybemondása nem tükrözött (jobbra valóban jobbra), Breen
  közvetítése nem szünetelteti az odavezetést, régi szkenner-
  kiválasztás nem kerüli meg az automissiont, a szkennerszűrő
  pályaváltáskor visszaáll.
- **Darabolt szerverüzenetek és jelenetjavítás (0.9.7).** A Source
  motor user message korlátja 255 bájt: a szkenner pillanatképét,
  az odavezetési útvonalat és a célpontlistát a szerver most
  sorszámozott darabokban küldi, a kliens összefűzi és darabonként
  naplózza. A laborjelenetek pontos koreografiafájl alapján
  illeszkednek (lab01–lab04, teleport01), a nag/loop kis jelenetek
  nem mondanak leírást és nem szüneteltetik az odavezetést, a
  beszélő bemondása megmarad. Alyx követésénél a pontos
  osztályegyezés kötelező. Az **I** diagnosztika bemondja az
  automission és jelenetszünet állapotát, az utolsó szkenner
  objektum-, darab- és nyers entitásszámát.
- **Üdítőautomata és automission (0.9.6).** Kleiner laborjának
  titkos bejárata, az üdítőautomata modellnév alapján kerül be a
  szkennerbe magyar névvel, küldetéscélként jelölve: **V** bemondja,
  **G** odavezet hozzá, **B** odavezet, használja, megvárja a
  nyitást, és átvezet a laborba Alyx után. A kézi segítségek
  (G/B/V/Shift+V/N/O/E) minden esetben bemondással indulnak, vagy
  pontos okot mondanak. Az **automission mód** kapcsolható
  (Beállítások menü, alapból kikapcsolva, a kézi mód az
  alapértelmezett): bekapcsolva a **G** egyszeri megnyomására a mod
  végigvezet a küldetéspontokon, akciópontoknál a B rész-lépéseivel,
  jelenet alatt szünetelve, harcban megállva és átadva az
  irányítást; G újraindításával vagy mozgásbillentyűvel leállítható.
- **Teszt-ugrás (0.9.3).** A **Shift+F12** vagy a kampánymenü
  „Teszt: ugrás a következő pályára” pontja a következő pályára ugrik,
  bemondással. Egyértelműen tesztfunkció, nem a normál játékmenet
  része: arra való, hogy a jelenetfelismerés és a későbbi szakaszok
  akkor is tesztelhetők legyenek, ha az odavezetés elakad. A
  fejezetválasztás a bemondott menüben: Játékválasztás, kampány,
  Fejezetválasztás, fejezet kiválasztása Enterrel.
- Diagnosztikai entitásnapló, amelyből a további pályák lépésadatbázisa
  és az automatikus odavezetés célpontjai készülnek.
- Teljes naplózás a mod mappájába, hibakereséshez visszaküldhető fájlokkal.

Amit még **nem** tud: a játék saját
menüjének felolvasása (a saját bemondott menü már megvan),
feliratszöveg szó szerinti bemondása (a jelenetleírás és a beszélő
bemondása már megvan; a hangtokenek naplózódnak a felirat-annotációhoz),
teljesen igazolt automatikus tűzharc. Ezek a következő
mérföldkövek; a célpont-rögzítés, a szkenner és az odavezetés váza
már megvan (lásd fent), de a nézésvezérlés, a rálátás, az automatikus
tüzelés, a szkenner entitásgyűjtése és az odavezetés mozgásvezérlése
éles működését a Windows-build utáni játékteszt igazolja.

## Szükséges

- Windows, Steam, Half-Life 2 egyesített kiadás: egyetlen telepítés
  (AppID 220) tartalmazza az Episode One és Episode Two kampányt is,
  külön epizódelepítés nem kell.
- **Source SDK Base 2013 Singleplayer** a Steamben. Telepítés: Steam
  könyvtár → szűrő: Eszközök (Tools) → „Source SDK Base 2013
  Singleplayer” → Telepítés. Ha a mod nem indul, a SDK Base
  tulajdonságainál a Béták fülön válaszd az `upcoming` ágat, ha elérhető.
- NVDA magyar hanggal (a beszéd a Tolk könyvtáron keresztül az NVDA-t
  használja; NVDA nélkül SAPI tartalék szól).

## Telepítés telepítővel (a CI-build után)

1. Futtasd a `hl2_accessmod_telepito_<verzió>.exe` fájlt. Szabványos
   Windows-varázsló, NVDA-val felolvasható.
2. A telepítő észleli a Steam telepítését, ellenőrzi az egyesített
   Half-Life 2 telepítést (AppID 220, `common\Half-Life 2` alatt a
   `hl2`, `episodic` és `ep2` mappákkal) és a Source SDK Base 2013
   Singleplayer meglétét. Ha valamelyik hiányzik, magyarul figyelmeztet
   és elmondja a telepítés lépéseit; a modot ettől még feltelepítheted.
3. A mod a `Steam\steamapps\sourcemods\hl2_accessmod` mappába kerül.
   Asztali és Start menü parancsikon is készül, eltávolítóval együtt.
4. Indítsd újra a Steamet, hogy a mod megjelenjen a könyvtárban, vagy
   használd a parancsikont.

## Kézi telepítés hordozható zipből (a CI-build után)

1. Csomagold ki a `hl2_accessmod_m0_<verzió>.zip` fájlt.
2. A benne lévő `hl2_accessmod` mappát másold ide:
   `Steam\steamapps\sourcemods\hl2_accessmod`
   (a Steam mappa helye jellemzően `C:\Program Files (x86)\Steam`).
3. Indítsd újra a Steamet. A mod „Half-Life 2 - AccessMod”
   néven jelenik meg a könyvtárban.

A telepítés nem módosítja az eredeti HL2-telepítést. Eltávolítás:
telepítő esetén a Windows „Alkalmazások” listájából vagy a Start menü
eltávolító parancsikonjával; kézi telepítésnél a
`sourcemods\hl2_accessmod` mappa törlésével. A naplók és mentések a
mod mappájában maradnak eltávolítás után is, kézzel törölhetők.

## Frissítés

A frissítés soha nem történik meg magától: új verziót csak akkor
telepítesz, amikor te letöltöd és elindítod az új telepítőt vagy
kicsomagolod az új zipet. A mod legfeljebb bemondott értesítést ad
arról, hogy új verzió érhető el (kikapcsolható:
`accessmod_update_check 0`).

Melyik verzió fut nálad? Induláskor a mod bemondja („AccessMod 0.9.4
betöltve”), a bemondott menü (F2) címében is szerepel, és az
`accessmod_version` konzolparancs is bemondja. Hibajelentéshez mindig
add meg a verziószámot.

### Frissítés telepítővel (ajánlott)

1. Töltsd le az új `hl2_accessmod_telepito_<verzió>.exe` fájlt, és
   indítsd el. NVDA-val felolvasható, szabványos varázsló.
2. Ha korábbi telepítést talál, a telepítő magyarul elmondja: melyik
   verzióról melyikre frissítesz, és hogy a beállításaid,
   billentyűprofilod, mentéseid és naplóid megmaradnak. Az „Igen”
   gombbal hagyod jóvá a frissítést; „Nem” esetén semmi nem változik.
3. A telepítés megkezdése előtt biztonsági másolat készül a
   felhasználói adataidról ide:
   `sourcemods\hl2_accessmod\backup\pre-<régi verzió>-<dátum>\`
   (billentyűprofil és cfg fájlok, `save` mentések, naplók). Ha a
   biztonsági mentés nem sikerül, a telepítés el sem indul, és a
   meglévő telepítésed érintetlen marad.
4. A programfájlok frissülnek, de a felhasználói fájlokat a telepítő
   nem írja felül: a `cfg\accessmod_keys.cfg` billentyűprofil, a
   saját `cfg\accessmod.cfg` beállításaid, a `save` mentéseid és a
   naplóid megmaradnak.
5. Indítsd újra a Steamet, majd a modot. Induláskor hallanod kell az
   új verziószámot: „AccessMod <új verzió> betöltve”.

### Frissítés hordozható zipből

1. Töltsd le és csomagold ki az új `hl2_accessmod_m0_<verzió>.zip`
   fájlt egy külön mappába.
2. Előbb készíts biztonsági másolatot a meglévő
   `sourcemods\hl2_accessmod` mappádról (másold le egy másik helyre),
   vagy legalább ezekről: `cfg\accessmod_keys.cfg` (billentyűprofil),
   `cfg\accessmod.cfg` és `cfg\config.cfg` (beállítások), `save`
   mappa (mentések), `*.log` naplók.
3. A kicsomagolt `hl2_accessmod` mappa tartalmát másold a meglévő
   `sourcemods\hl2_accessmod` mappába, a fájlok felülírását
   engedélyezve. A zip nem tartalmaz felhasználói adatokat, ezért a
   billentyűprofilod, mentéseid és naplóid nem íródnak felül; a
   `cfg\accessmod.cfg` viszont felülíródhat, ha a másolásnál ezt
   választod — ha saját beállításaid vannak benne, azt a fájlt ne
   írd felül, vagy másold vissza a biztonsági másolatból.
4. Indítsd újra a Steamet és a modot, és ellenőrizd az induláskor
   bemondott verziószámot.

### Visszaállás az előző verzióra

Ha az új verzióval gond van, vissza tudsz állni:

1. Futtasd a korábbi verzió telepítőjét (vagy csomagold ki a korábbi
   zipet a fenti lépésekkel). A telepítő figyelmeztet, hogy régebbi
   verzióra állsz vissza, és jóváhagyást kér; a beállításaid és
   mentéseid ilyenkor is megmaradnak, és újabb biztonsági másolat is
   készül.
2. Ha a beállításaid vagy mentéseid mégis sérültek, másold vissza
   őket a `backup\pre-<régi verzió>-<dátum>` mappából a mod
   mappájába (`cfg` és `save` mappák, naplók). A legutóbbi mentés
   helyét a `backup\LAST_BACKUP.txt` tartalmazza.

### Frissítésellenőrzés

- A közzétett legfrissebb verzió adatai egy kis szövegfájlban
  jelennek meg a GitHub release oldalon:
  `accessmod_latest_version.txt` (verziószám, letöltési oldal címe,
  rövid magyar újdonságleírás).
- Ha ezt a fájlt letöltöd a mod `cfg` mappájába, a mod induláskor
  helyben összehasonlítja a telepített verzióval, és csak akkor szól,
  ha újabb verzió érhető el. Fájl vagy internet nélkül csendben
  kihagyja az ellenőrzést, hibaüzenet nélkül.
- Kézi ellenőrzés: F2 → Beállítások → „Verzió és frissítés
  ellenőrzése”, vagy az `accessmod_update_check_now` konzolparancs.
  Ilyenkor azt is bemondja, ha naprakész vagy.
- Kikapcsolás: `accessmod_update_check 0`.
- A mod soha nem tölt le és nem telepít frissítést magától: az
  értesítés után te döntöd el, letöltöd-e az új telepítőt vagy zipet.
  A hálózati letöltés automatizálása későbbi mérföldkő, ugyanezzel a
  jóváhagyásos elvvel.

## Indítás és első pálya

1. Indítsd el az NVDA-t.
2. Indítsd el a modot a Steam könyvtárból vagy a parancsikonnal.
   Induláskor hallanod kell: „AccessMod 0.9.4 betöltve.
   Képernyőolvasó észlelve: NVDA.”
3. Nyomd meg az **F2** billentyűt: a bemondott AccessMod menü szólal
   meg. **F3** következő elem, **F4** kiválasztás, **F5** vissza.
   Játékválasztás → Half-Life 2 / Episode One / Episode Two, azon
   belül új játék, fejezetválasztás vagy folytatás — ugyanaz a
   szerkezet, mint az egyesített kiadás főmenüjében, csak bemondva.
   Az első teszthez ajánlott a történet eleje: Half-Life 2 → Új játék
   (`d1_trainstation_01`), mert ehhez van küldetésútmutató- és
   jelenetminta (G-Man bevezetője). Pálya konzolból is indítható
   (`map d1_trainstation_01`), ha a fejlesztői konzol engedélyezve van.

4. Pályabetöltéskor a mod bemondja a kampányt, a pályanevet és az első
   feladatot.

## Billentyűk és parancsok

A billentyűket a `cfg/accessmod.cfg` állítja be induláskor, de nem kell
fájlt szerkesztened: a bemondott menüben (F2 → Beállítások →
Billentyűbeállítások, vagy `accessmod_keys` parancs) minden játék- és
modbillentyű testreszabható. Műveletet választva „Nyomd meg az új
billentyűt" állapotba lépsz; Escape megszakít. Ütközésnél a mod bemondja,
melyik művelet használja már a billentyűt, és választhatsz: csere,
felülírás vagy mégse. Az Insert és Caps Lock billentyűkre külön
figyelmeztet, mert ezek az NVDA módosítóbillentyűi lehetnek. A saját
kiosztásod a `cfg/accessmod_keys.cfg` profilba mentődik, és induláskor
az `accessmod.cfg` után töltődik be, tehát felülírja az alapértelmezést.
Exportálás megosztáshoz vagy biztonsági mentéshez:
`accessmod_keys_export [fájlnév]`, importálás:
`accessmod_keys_import [fájlnév]` (a fájl a mod `cfg` mappájában van;
minta: `cfg/accessmod_keys_pelda.cfg`). Az alapértelmezett kiosztás a
menü utolsó előtti pontjával állítható vissza, megerősítés után.
Megjegyzés: a gyorsmentés és gyorsbetöltés alapból nincs billentyűhöz
rendelve, mert a HL2 alapértelmezett F6/F9 billentyűit az AccessMod
állapot- és beszédmegállítás-bemondása használja; a menüben szabad
billentyűre teheted őket.

Az alapértelmezett kiosztás:

| Billentyű | Parancs | Működés |
|---|---|---|
| F2 | `accessmod_menu` | Bemondott menü: játékválasztás, fejezetek, folytatás |
| F3 | `accessmod_menu_next` | Menü: következő elem |
| F4 | `accessmod_menu_select` | Menü: kiválasztás |
| F5 | `accessmod_menu_back` | Menü: vissza / bezárás |
| H | `accessmod_health` | Életerő és páncél gyors bemondása |
| F6 | `accessmod_status` | Életerő, páncél, fegyver, lőszer bemondása |
| F7 | `accessmod_objective` | Aktuális feladat és instrukció megismétlése |
| F8 | `accessmod_hint` | Fokozatos segítség; minden nyomás részletesebb |
| F9 | `accessmod_speech_stop` | Beszéd megszakítása |
| F10 | `accessmod_history_prev` | Korábbi üzenet az üzenettörténetben |
| F11 | `accessmod_history_next` | Későbbi üzenet az üzenettörténetben |
| F12 | `accessmod_objective_next` | Következő küldetéslépés (kézi váltás) |
| J | `accessmod_scene_repeat` | Aktuális vagy legutóbbi jelenetleírás megismétlése |
| T | `accessmod_target` | Célpont rögzítése / következő célpont (Shift+T: előző) |
| U | `accessmod_target_release` | Célpont elengedése |
| K | `accessmod_combat_mode` | Harcsegítség fokozatának váltása, bemondva |
| V | `accessmod_scan` | Környezet áttekintése szkennerrel (Shift+V: következő objektum) |
| N | `accessmod_scan_filter` | Szkenner kategóriaszűrő váltása, bemondva |
| G | `accessmod_nav_toggle` | Automatikus odavezetés indítása / leállítása az aktuális célhoz |

Az új billentyűk indoklása: a V egyjátékos módban nem alapfunkció
(többjátékosban a nézőmozgást, `+moveup`-ot írja felül), az N a HL2
alapkiosztásában szabad, a G többjátékosban a fegyvereldobást
(`dropprimary`) írja felül, egyjátékosban nem játékfunkció. Mindhárom
átköthető a bemondott billentyűbeállító menüben, ahol a szkenner és az
odavezetés összes művelete (összesen 42 művelet) szerepel.

További konzolparancsok:

- `accessmod_menu_prev` — menü: előző elem.
- `accessmod_objective_prev` — előző küldetéslépés.
- `accessmod_speech_repeat` — utolsó üzenet megismétlése.
- `accessmod_test_speech` — beszédteszt.
- `accessmod_version` — verziószám bemondása (hibajelentéshez).
- `accessmod_update_check_now` — frissítésellenőrzés most; csak
  értesítést ad, automatikus telepítés nincs.
- `accessmod_scene_test` — jelenetjelzés tesztbemondása valódi jelenet
  nélkül.
- `accessmod_keys` — bemondott billentyűbeállítás megnyitása.
- `accessmod_keys_export [fájlnév]` — kiosztás exportálása a `cfg`
  mappába (megosztáshoz, biztonsági mentéshez).
- `accessmod_keys_import [fájlnév]` — kiosztás importálása a `cfg`
  mappából; az ismeretlen sorokat kihagyja, a többit átveszi és menti.
- `accessmod_target_next` / `accessmod_target_prev` — következő / előző
  célpont rögzítése (külön billentyűre is tehető a menüben).
- `accessmod_scan_next` / `accessmod_scan_prev` — szkenner: következő /
  előző objektum (külön billentyűre is tehető a menüben).
- `accessmod_nav_stop` — automatikus odavezetés leállítása (külön
  billentyűre is tehető a menüben).
- `accessmod_dump_entities` — entitáslista naplózása az
  `accessmod_entities.log` fájlba (diagnosztika, lépésadatbázishoz).

Beállítások (konzolban vagy `cfg/accessmod.cfg`-ben):

- `accessmod_speech_enabled 1` — beszéd ki/be.
- `accessmod_health_warnings 1` — alacsony életerő automatikus
  figyelmeztetése ki/be.
- `accessmod_health_warn_threshold 50`,
  `accessmod_health_danger_threshold 30`,
  `accessmod_health_critical_threshold 15` — a figyelmeztetési
  küszöbök HP-ban. 50 alatt figyelmeztet, 30 alatt veszélyt, 15 alatt
  kritikus életerőt mond be, a páncéllal együtt.
- `accessmod_health_repeat_drop 10` — ugyanazon a szinten ennyi HP
  további csökkenés után ismétel a figyelmeztetés. Gyógyuláskor a
  szint visszaáll, így újabb csökkenéskor újra jelez.
- A H billentyű kötése a `cfg/accessmod.cfg`-ben átírható, ha ütközik
  a megszokott kiosztásoddal (a fájl induláskor lefut, és felülírja a
  korábbi H-kötést).
- `accessmod_scene_announce 1` — átvezető jelenetek jelzése: 0 kikapcsolva,
  1 csak adatbázisban ismert, fontos jelenetek, 2 minden koreografált
  jelenet (annotációhoz). NPC egysoros válaszok és idle-jelenetek
  soha nem mondódnak be.
- `accessmod_scene_narration 1` — jelenetleírás (mi történik, ki beszél,
  mit tegyél) bemondása a jelenet elején.
- `accessmod_scene_speakers 1` — beszélő bemondása jelenet közben,
  beszélő váltásakor.
- `accessmod_scene_pause_guidance 1` — automatikus odavezetés és
  lépésváltás szüneteltetése jelenet alatt.
- `accessmod_combat_assist 1` — harcsegítség foka: 0 csak bemondás,
  1 célzás rásegítés, 2 teljes automatikus célzás, 3 automatikus
  tűzharc. A K billentyűvel és a bemondott menüből is váltható.
- `accessmod_combat_auto_fire 0` — automatikus tüzelés külön kapcsolója;
  tüzelés csak 2-es vagy 3-as fokozatban, ezzel együtt indul, látható
  célpontra és kis szöghibával.
- `accessmod_target_range 60` — célpontkeresés hatótávolsága méterben.
- `accessmod_target_announce_hits 1` — találat bemondása a rögzített
  célponton ki/be.
- `accessmod_scan_range 40` — szkenner hatótávolsága méterben.
- `accessmod_scan_clock 1` — óralap szerinti irány bemondása a
  szkennerben ki/be.
- `accessmod_nav_progress_interval 10` — odavezetés közben a
  hátralévő távolság bemondásának időköze másodpercben (0 = ki).
- `accessmod_adaptive_help 1` — adaptív segítség felajánlása többszöri
  halál/elakadás után. A mod felajánlja az erősebb segítséget, de soha
  nem kapcsolja be magától.
- `accessmod_update_check 1` — frissítésellenőrzés ki/be. Csak
  bemondott értesítés új verzióról; a frissítés soha nem történik meg
  magától és a jóváhagyásod nélkül (lásd a „Frissítés” fejezetet).

## Küldetésútmutató

Kampányonként tagolt adatbázis, pályánként egy lépésfájl:
`resource/accessmod/missions/hl2/<pályanév>.txt` (Half-Life 2),
`missions/ep1/<pályanév>.txt` (Episode One),
`missions/ep2/<pályanév>.txt` (Episode Two). A kampányt a pályanév
előtagja adja (`d1_`/`d2_`/`d3_`, `ep1_`, `ep2_`).
Minden lépés magyarul tartalmazza: mi a feladat, merre kell haladni, mit
kell csinálni (kapcsoló, tárgy, fejtörő, harc), mi történik utána, és
három segítségszintet. Harci szakasznál a mod előre figyelmeztet, és
elmondja, milyen harcsegítség érhető el. A formátum leírása:
`resource/accessmod/missions/README.md`. A `d1_trainstation_01`
(HL2 eleje) és az `ep1_citadel_00` (szerkezeti minta) kezdő szakasza
minta: koordináták nélkül készült, kézi lépésváltással; az
első teszt entitásnaplója alapján pontosítjuk, és onnantól az
automatikus lépésváltás és odavezetés is ezekre a célpontokra épül.
Az annotálási sorrend a történetet követi: előbb a Half-Life 2
kampánya (`d1_trainstation_01`-től), utána az Episode One, végül az
Episode Two. A `d1_trainstation_01` küldetésmintája már elkészült.

## Jelenetadatbázis

Kampányonként tagolt, pályánkénti jelenetleírások:
`resource/accessmod/scenes/hl2/<pályanév>.txt`,
`scenes/ep1/<pályanév>.txt`, `scenes/ep2/<pályanév>.txt`. Minden
jelenet magyarul tartalmazza: cím, mi történik, ki beszél, a párbeszéd
összefoglalása, mit tegyen a játékos közben, mi a feladat utána, és
kb. meddig tart. Az illesztés entitásnév, koreografiafájl vagy annak
részlete alapján történik; a formátum leírása:
`resource/accessmod/scenes/README.md`. Minták: a HL2 eleje
(`d1_trainstation_01`: G-Man bevezetője, Dr. Breen beszéde) és az
Episode One nyitójelenetei szerkezeti mintaként. Az illesztések
játékbeli igazolásra várnak: minden jelenetesemény naplózódik
(entitásnév, koreografiafájl, beszélő, hangtoken), ebből rögzítjük a
pontos értékeket.

## Naplók és hibajelentés

A mod mappájában (`sourcemods\hl2_accessmod\`) készül:

- `accessmod_client.log` — kliens: Tolk/NVDA állapot, bemondások, pályák.
- `accessmod_server.log` — szerveroldali inicializálás és pályabetöltés.
- `accessmod_entities.log` — entitáslista az `accessmod_dump_entities`
  parancs után.

Hiba esetén ezt a három fájlt küldd vissza, ezzel a rövid sablonnal:

```
AccessMod verziószám (induláskor bemondva, vagy accessmod_version parancs):
Indult-e a mod a Steam könyvtárból? igen/nem
Beszélt-e az NVDA induláskor? igen/nem, mit mondott?
Betöltődött-e a d1_trainstation_01 pálya? igen/nem
Jelezte-e a mod a G-Man jelenet kezdetét és végét? igen/nem, mit mondott?
Működött-e a J billentyű jelenetismétlése? igen/nem
Működött-e a billentyűbeállítás (F2 -> Beállítások -> Billentyűbeállítások)? igen/nem
Rögzült-e az új billentyű, és jelezte-e az ütközést? igen/nem, mit mondott?
Működött-e az F2 bemondott menü (játékválasztás, fejezetválasztás)? igen/nem
Működött-e az F6 állapotbemondás és az F7 feladatbemondás? igen/nem
Bemondta-e a H billentyű az életerőt és a páncélt? igen/nem
Jelzett-e automatikusan alacsony életerőnél (50/30/15 HP)? igen/nem
Rögzített-e célpontot a T billentyű, és bemondta-e a nevét, távolságát, irányát, életerejét? igen/nem, mit mondott?
Működött-e a következő/előző célpont (T / Shift+T) és az elengedés (U)? igen/nem
Bemondta-e a találatot, az ölést és a célpontvesztést? igen/nem
Ráfordult-e a nézés a célpontra 1-es/2-es fokozatban? igen/nem
Bemondta-e a V billentyű a környezet áttekintését kategóriánként? igen/nem, mit mondott?
Működött-e a Shift+V következő objektum és az N kategóriaszűrő? igen/nem
Elindult-e a G billentyűvel az odavezetés, és bemondta-e az indulást/megérkezést/elakadást? igen/nem, mit mondott?
Volt-e összeomlás vagy hibaüzenet? igen/nem, mi volt a szöveg?
Naplófájlok csatolva: igen/nem
```

## Hibaelhárítás

- **Nincs beszéd induláskor.** Fut-e az NVDA? A mod `bin` mappájában ott
  van-e a `Tolk.dll` és az `nvdaControllerClient32.dll`? Nézd meg az
  `accessmod_client.log` fájlt: szerepelnie kell a Tolk inicializálásának
  és az észlelt képernyőolvasónak. Konzolban az `accessmod_test_speech`
  parancs beszédtesztet ad.
- **A mod nem jelenik meg a Steam könyvtárban.** A mappa neve pontosan
  `hl2_accessmod` legyen a `steamapps\sourcemods` alatt, benne a
  `gameinfo.txt` fájllal, majd indítsd újra a Steamet.
- **A mod nem indul / hiányzó tartalom hiba.** Telepítve van-e az
  egyesített Half-Life 2 (AppID 220) és a Source SDK Base 2013
  Singleplayer? Próbáld az SDK Base `upcoming` bétaágát. A pontos
  hibaüzenetet és a naplókat küldd vissza.
- **Az Episode One elindul, a sima Half-Life 2 nem.** A HL2
  kampánypályák az egyesített telepítés `hl2/maps` mappájában vannak,
  a mod onnan mountolja őket (`../Half-Life 2/hl2` az SDK Base
  tartalma után). Ehhez a Half-Life 2-nek és a Source SDK Base 2013
  Singleplayernek ugyanabban a Steam könyvtárban kell lennie
  (`steamapps/common` alatt egymás mellett). Ha a pálya mégsem tölt
  be, a mod bemondja a hibát; a pontos ok az
  `accessmod_client.log` fájlban van (`Palyabetoltes SIKERTELEN`
  vagy `IDOTULLEPES` sor).
- **A pálya betölt, de nincs feladatbemondás.** Az F7 billentyűvel kérd
  le; ha azt mondja, nincs útmutató ehhez a pályához, a lépésfájl nem
  töltődött be — a kliensnapló megmondja, melyik útvonalon kereste.

## Build forrásból

A telepíthető csomag Windowson készül, két úton:

1. **GitHub Actions (ajánlott):** a forrás egy GitHub repóba kerül, a
   `.github/workflows/build.yml` workflow `windows-latest` gépen fut,
   és artifactként adja a hordozható zipet és a telepítőt. Ehhez nem
   kell fejlesztőeszköz a saját gépeden.
2. **Helyi Windows build:** Visual Studio 2022 (MSVC v143 x86/x64 build
   tools, Windows SDK), Git és Python 3 mellett:

   ```powershell
   .\ci\build-windows.ps1 -Version 0.9.4
   ```

A build rögzített commitról tölti le a Valve Source SDK 2013-at
(`20709ee115380dea9bdab5da70243262d25ae1dd`) és a Tolkot
(`e5149f0cb6ef9b941673017e0e7b7c409e485fbe`), alkalmazza a
`src/patches/0001-accessmod-hooks.patch` módosítást, VPC-vel episodic
projekteket generál, MSBuilddel Release/Win32 `client.dll` és
`server.dll` fájlokat fordít, forrásból fordítja a Tolk x86 DLL-t
(JNI nélkül), majd zipet és — Inno Setup megléte esetén — telepítőt készít.

Linuxon csak a motorfüggetlen részek ellenőrizhetők:

```bash
g++ -std=c++11 -I src/accessmod/shared tests/test_speech_queue.cpp -o /tmp/test_speech_queue && /tmp/test_speech_queue
g++ -std=c++11 -I src/accessmod/shared tests/test_health_monitor.cpp -o /tmp/test_health_monitor && /tmp/test_health_monitor
g++ -std=c++11 -I src/accessmod/shared tests/test_campaign_menu.cpp -o /tmp/test_campaign_menu && /tmp/test_campaign_menu
g++ -std=c++11 -I src/accessmod/shared tests/test_scene_monitor.cpp -o /tmp/test_scene_monitor && /tmp/test_scene_monitor
g++ -std=c++11 -I src/accessmod/shared tests/test_key_bindings.cpp -o /tmp/test_key_bindings && /tmp/test_key_bindings
g++ -std=c++11 -I src/accessmod/shared tests/test_targeting.cpp -o /tmp/test_targeting && /tmp/test_targeting
g++ -std=c++11 -I src/accessmod/shared tests/test_update_check.cpp -o /tmp/test_update_check && /tmp/test_update_check
g++ -std=c++11 -I src/accessmod/shared tests/test_scanner.cpp -o /tmp/test_scanner && /tmp/test_scanner
g++ -std=c++11 -I src/accessmod/shared tests/test_navigation.cpp -o /tmp/test_navigation && /tmp/test_navigation
g++ -std=c++11 -I src/accessmod/shared tests/test_menu_key_poll.cpp -o /tmp/test_menu_key_poll && /tmp/test_menu_key_poll
g++ -std=c++11 -I src/accessmod/shared tests/test_map_load_watch.cpp -o /tmp/test_map_load_watch && /tmp/test_map_load_watch
python3 tests/test_mission_format.py
python3 tests/test_scene_format.py
```

## Licenc és harmadik felek

- A mod saját kódja és adatfájljai (küldetéslépések, magyar szövegek).
- **Tolk** (https://github.com/dkager/tolk), LGPLv3: külön DLL-ként,
  licencszöveggel szállítva (`bin/LICENSE-Tolk.txt`); forrása a fenti
  linken, rögzített commitról épül.
- **NVDA klienskönyvtár**, LGPL-2.1 (`bin/LICENSE-NVDA.txt`).
- A kliens/szerver DLL-ek a Valve Source SDK 2013 kódjára épülnek,
  a Source 1 SDK licenc feltételei szerint, nem kereskedelmi célra.
- Játékfájlokat (pálya, modell, hang, felirat) a csomag nem tartalmaz;
  azokat futásidőben a saját Steam-telepítésedből mountolja a motor.
- A mod singleplayer, csak a saját játékodban működik.


## Episode One sprint (0.11.0)

Episode One küldetés- és jelenetadat az első Zombine-támadásig:
`ep1_citadel_00`, `01`, `02`, `02b`, `03`, `04` és `ep1_c17_00`
a vonatüveg mögötti gránátos Zombine-ig. Nyitójelenet alatt nincs
vezetés; a jelenet végén a mod bemondja, hogy az irányítás újra a
játékosnál van. Dogtól gravitációs fegyver, deszkák/rámpa, párkány,
autó, furgon, erőterek, gördülő aknák, energia-hidak/gömbök, liftek,
zuhanó törmelék, mag, vonat és sötét alagutak támpontokkal,
akadályfigyelmeztetésekkel és B rész-lépésekkel. Kézi G/B/V/O/E az
alap, automission opcionális. Zombine- és élőgránát-figyelmeztetés
külön bemondással. Játékbeli teszt nélkül nem állítjuk, hogy
végigjátszható.

## Odavezetés-javítás (0.12.0)

A 2026-12-27-i visszajelzés („csak bolyong, szinte sehol nem találja a
kiutat; a vasútállomásról nem lehet kijutni a kihallgatószobáig és onnan
az ablakon") után kódból és a korábbi naplókból több gyökérokot javítottunk:

- A szerver hull-trace-e eddig az NPC-ket is akadálynak számította
  (MASK_SOLID), így a sorban álló utasok teste zárta el az útvonal
  bekötését és egyszerűsítését. Most csak világ/ajtó/tárgy számít.
- Az AI node-linkek NPC-knek készültek, átvezethettek forgókapun, zárt
  ajtón, kerítésen. A kész útvonal minden szakaszát játékosméretű
  hull-trace ellenőrzi; a járhatatlan élt kizárva újratervez a mod
  (napló: „Odavezetes jarhatatlan AI-el kizarva").
- Haladás közben nincs többé átlós előre+oldalazás (fal mentén
  csúsztatott, útpont körül keringett): előbb fordul, kanyarban és
  útpont közelében lassan halad.
- Elakadás- és bolyongás-észlelés gyorsabb; elhaladt útpontért nem
  fordul vissza.
- Kézi G/B szkriptelt sor végén a küldetéslépés is továbblép (eddig
  csak automissionben), és a rögzített célpontos vasútállomási
  lépéseknél is a szkriptelt sor fut támpont-bemondással.

Ez játékbeli teszt nélkül készült: a vasútállomás → kihallgatószoba →
ablak útvonalat a tesztkártya szerint kell végigpróbálni, elakadáskor
I diagnosztika + friss client/server log kell a pontosításhoz.

## Audio-előtöltés (0.11.1)

A késve érkező játékhangok ellen a mod induláskor lefuttatja a
`cfg/accessmod_audio.cfg` fájlt: `cl_forcepreload 1`,
`sv_forcepreload 1`, `snd_async_fullyasync 0`,
`snd_async_minsize 262144`, `snd_mixahead 0.1`, `snd_mix_async 1`,
`snd_noextraupdate 0`, `snd_pitchquality 1`. A cél, hogy a pálya
hangjai betöltéskor kerüljenek memóriába; ez hosszabb
pályabetöltést okozhat. A fájlt a telepítő frissítéskor felülírja,
a saját felülbírálás a `cfg/accessmod.cfg` fájlba írható, mert az
az audio-konfiguráció után fut. Játékbeli teszt dönti el, javít-e a
késésen.
