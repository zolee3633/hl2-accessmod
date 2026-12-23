// Kontextus-akciósegítség motorfüggetlen logikája (0.9.1).
//
// Kérdés: „Bonyolultabb feladatot, mint felugrani a ládára, megfogni,
// leugrani róla, hogyan fogok tudni megcsinálni?” Válasz: egy
// akcióbillentyű (alapból B) a küldetéslépéshez tartozó rész-lépések
// sorát hajtja végre, minden rész-lépést bemondva: odavezetés a
// tárgyhoz, szembefordulás, használat, ugrás a ládára, leugrás,
// létra, gravitációs fegyveres megfogás.
//
// Őszinte határok:
//  - Szkriptelt: a d1_trainstation_01..05 ismert puzzle/climb/use
//    lépéseihez kézzel írt akciósor tartozik (létra -> láda -> ablak,
//    kerítés átmászása ládákkal, deszkák, ablak, HEV ruha).
//  - Általános: minden más lépésnél a rendszer az akció típusa és a
//    közeli objektum alapján állít össze sort (odavezetés + használat,
//    ládaugrás, létra, megfogás). Ez nem tudja garantálni, hogy egy
//    ismeretlen pálya fejtörője megoldódik; elakadáskor bemondja, hol
//    tart, és a B újranyomása a következő rész-lépésre ugrik.
#pragma once
#include <string>
#include "scanner.h"
#include <vector>

namespace AccessModAction
{
	enum PhaseKind
	{
		PHASE_NAV = 0,     // odavezetés célhoz (targetClass/targetName)
		PHASE_USE,         // szembefordulás + használat (E)
		PHASE_JUMP_FORWARD,// ugrás előre (ládára, párkányra)
		PHASE_JUMP_DOWN,   // leugrás előre (ládáról, ablakból)
		PHASE_CROUCH_JUMP, // guggolva ugrás (ablak, szűk átjáró)
		PHASE_CLIMB,       // létra: használat + előre mászás
		PHASE_GRAB,        // tárgy megfogása (E vagy gravity gun jobb gomb)
		PHASE_DROP,        // tárgy elengedése (E)
		PHASE_PULL,        // gravity gun: tárgy magadhoz húzása
		PHASE_WAIT,        // várakozás (jelenet, ajtónyitás)
		PHASE_ANNOUNCE,    // csak bemondás
		PHASE_PUSH,        // gravity gun: tolás/lövés (bal gomb)
		PHASE_CROUCH_FORWARD, // guggolva előre
		PHASE_BACK,        // hátrálás
		PHASE_SPRINT_FORWARD, // sprint előre
		PHASE_FLASHLIGHT   // zseblámpa kapcsolása
	};

	struct Phase
	{
		int kind;
		std::string targetClass; // PHASE_NAV célja, "-" ha nincs
		std::string targetName;  // név vagy minta, "-" ha nincs
		std::string announceHu;  // rész-lépés bemondása induláskor
		double duration;         // időzített fázis hossza másodpercben
		bool hasTargetPos;       // rögzített célkoordináta (0.9.9)
		float targetPos[3];
		Phase() : kind( PHASE_ANNOUNCE ), targetClass( "-" ),
			targetName( "-" ), duration( 0.0 ), hasTargetPos( false )
		{
			targetPos[0] = targetPos[1] = targetPos[2] = 0.0f;
		}
		Phase( int k, const std::string &announce, double dur = 0.0,
			const std::string &cls = "-", const std::string &name = "-" )
			: kind( k ), targetClass( cls ), targetName( name ),
			  announceHu( announce ),
			  duration( dur > 0.0 ? dur :
				( k == PHASE_ANNOUNCE ? 1.8 : 0.0 ) ),
			  hasTargetPos( false )
		{
			targetPos[0] = targetPos[1] = targetPos[2] = 0.0f;
		}
	};

	struct Sequence
	{
		std::string titleHu;
		bool scripted; // kézzel írt sor az adott lépéshez
		std::vector<Phase> phases;
		Sequence() : scripted( false ) {}
	};

	inline Phase Nav( const std::string &cls, const std::string &announce,
		const std::string &name = "-" )
	{
		return Phase( PHASE_NAV, announce, 0.0, cls, name );
	}

	// Rögzített koordinátájú odavezetés: nem mozgó entitást követ,
	// ezért újratervezéskor sem vált célt (0.9.9, vasútállomás).
	inline Phase NavPos( float x, float y, float z,
		const std::string &announce )
	{
		Phase p( PHASE_NAV, announce );
		p.hasTargetPos = true;
		p.targetPos[0] = x;
		p.targetPos[1] = y;
		p.targetPos[2] = z;
		return p;
	}

	// Episode One szkriptelt sorok (0.11.0): támpontok, akadály-
	// figyelmeztetések és helyreállítás minden lépésnél. A sorok
	// entitásosztály-célokra vezetnek; koordináta csak játékbeli
	// naplóból kerülhet be, kitalált koordináta nincs.
	inline bool Ep1ScriptedForStep( const std::string &stepId, Sequence &out )
	{
		if ( stepId.compare( 0, 4, "ep1_" ) != 0 )
			return false;
		out.scripted = true;
		// Rövidítések a fázisokhoz.
		#define EP1_NAV(cls,txt) out.phases.push_back( Nav( cls, txt ) )
		#define EP1_PH(kind,txt,dur) out.phases.push_back( Phase( kind, txt, dur ) )
		#define EP1_ANN(txt) EP1_PH( PHASE_ANNOUNCE, txt, 2.2 )
		#define EP1_DONE(title) { out.titleHu = title; return true; }
		if ( stepId == "ep1_00_ebredes" ) {
			EP1_ANN( "Jelenet: Dog és Alyx ásnak ki a romok alól. Nincs vezetés és nincs teendőd: hallgasd végig. A mod bemondja, amikor az irányítás újra nálad van." );
			EP1_PH( PHASE_WAIT, "Várunk a mentőjelenet végére. B billentyűvel továbbléphetsz, ha Alyx már szól, hogy kövesd.", 25.0 );
			EP1_NAV( "npc_alyx", "Támpont: Alyx. Hozzá vezetlek, Dog is a közelben van. V szkenner bemondja a helyzetüket." );
			EP1_DONE( "Ébredés a romok alatt" );
		}
		if ( stepId == "ep1_00_gravgun" ) {
			EP1_NAV( "npc_dog", "Támpont: Dog, kezében a gravitációs fegyverrel. Hozzá vezetlek." );
			EP1_PH( PHASE_USE, "Vedd át a gravitációs fegyvert Dogtól E-vel.", 0.8 );
			EP1_ANN( "Ha nálad van, F6 bemondja fegyverként. Ha nem, B újrapróbálja, V szkenner megmutatja Dog és Alyx helyét." );
			EP1_DONE( "Vedd át a gravitációs fegyvert" );
		}
		if ( stepId == "ep1_00_deszkak" ) {
			EP1_ANN( "Akadály: fémrámpát tartó deszkák Alyx párkánya mellett. A gravitációs fegyver jobb gombja húz." );
			EP1_NAV( "movable", "A deszkákhoz, mozgatható tárgyhoz vezetlek." );
			EP1_PH( PHASE_PULL, "Deszka lehúzása jobb gombbal. Ismételd B-vel, amíg mind leesik és a rámpa lecsapódik.", 2.5 );
			EP1_PH( PHASE_PULL, "Következő deszka húzása.", 2.5 );
			EP1_ANN( "Ha a rámpa leesett, a következő lépés felvezet Alyxhoz. Ha nem, O akadályt mond, B újra húz." );
			EP1_DONE( "Húzd le a deszkákat" );
		}
		if ( stepId == "ep1_00_rampa" ) {
			EP1_NAV( "npc_alyx", "Fel a leesett fémrámpán Alyxhoz vezetlek. Támpont: Alyx a rádiónál." );
			EP1_PH( PHASE_WAIT, "Várunk, amíg Alyx rádiózik és Dog utat nyit. Maradj Alyx mellett.", 15.0 );
			EP1_DONE( "Menj fel Alyxhoz" );
		}
		if ( stepId == "ep1_00_parkany" ) {
			EP1_ANN( "Veszély: keskeny párkány, szakadék és lezuhanó törmelék. Lassan, guggolva haladunk." );
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva át a lezuhant repülőgép alatt.", 3.0 );
			EP1_PH( PHASE_JUMP_DOWN, "Leereszkedés az alsó párkányra.", 0.9 );
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva a cső alatt. Várd meg a lezuhanó törmeléket.", 3.0 );
			EP1_PH( PHASE_JUMP_FORWARD, "Ugrás át a párkány résén. Szakadék van alattad.", 0.9 );
			EP1_NAV( "movable", "Az utat elzáró autóhoz vezetlek." );
			EP1_PH( PHASE_PUSH, "Autó ellökése a gravitációs fegyver bal gombjával.", 0.6 );
			EP1_ANN( "Ha elakadtál: O akadály, V környezet, B újrapróbálja a rész-lépést. Ne ugorj vakon a szakadékba." );
			EP1_DONE( "Át a keskeny párkányon" );
		}
		if ( stepId == "ep1_00_van" ) {
			EP1_NAV( "vehicle", "Támpont: Dog által ledobott furgon. Az utasülés ajtajához vezetlek." );
			EP1_PH( PHASE_USE, "Szállj be a furgonba E-vel.", 0.8 );
			EP1_PH( PHASE_WAIT, "Várunk Alyxra, majd Dog átdobja a furgont a szakadék fölött. Ne szállj ki közben.", 20.0 );
			EP1_DONE( "Szállj be a furgonba" );
		}
		if ( stepId == "ep1_00_kiszallas" ) {
			EP1_PH( PHASE_USE, "Szállj ki a furgonból E-vel.", 0.8 );
			EP1_PH( PHASE_WAIT, "Várunk, amíg a furgon lezuhan a szakadékba.", 4.0 );
			EP1_NAV( "npc_alyx", "Alyx után a folyosóra vezetlek. Támpont: tűz és rövid híd, óvatosan." );
			EP1_DONE( "Szállj ki a furgonból" );
		}
		if ( stepId == "ep1_01_ablak" ) {
			EP1_ANN( "Támpont: átlátszó üvegjárda, balra korlát. Akadály: szakadék a korlát mögött." );
			EP1_NAV( "exit", "A korláthoz, a kijárat felé vezetlek." );
			EP1_PH( PHASE_JUMP_FORWARD, "Ugrás át a korláton az alsó szintre.", 0.9 );
			EP1_NAV( "npc_alyx", "Várj Alyxra, hozzá vezetlek." );
			EP1_DONE( "Ugorj át a korláton" );
		}
		if ( stepId == "ep1_01_eroer" ) {
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek a konzolhoz. Veszély: nagy erőtér, ne menj bele." );
			EP1_PH( PHASE_WAIT, "Várunk, amíg Alyx leengedi a kis erőteret.", 12.0 );
			EP1_DONE( "Alyx kinyitja az erőteret" );
		}
		if ( stepId == "ep1_01_lift_le" ) {
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva a leszakadás széléhez.", 2.5 );
			EP1_PH( PHASE_JUMP_DOWN, "Leereszkedés az átlátszó liftre. Sérülhetsz, de túléled.", 0.9 );
			EP1_NAV( "movable", "A liften lévő fémtörmelékhez vezetlek." );
			EP1_PH( PHASE_PULL, "Törmelék lehúzása a liftről jobb gombbal, majd dobd el bal gombbal.", 2.0 );
			EP1_PH( PHASE_PUSH, "Törmelék eldobása.", 0.6 );
			EP1_NAV( "charger", "Támpont: fali töltőállomás. Hozzá vezetlek." );
			EP1_PH( PHASE_USE, "Töltőállomás használata: E-t nyomva tartva töltődsz, H bemondja az eredményt.", 2.0 );
			EP1_DONE( "Ereszkedj le a lifthez" );
		}
		if ( stepId == "ep1_01_rollermine_gomb" ) {
			EP1_NAV( "func_button", "A kapcsolópanelhez vezetlek a járda végén." );
			EP1_PH( PHASE_USE, "Kapcsoló használata E-vel: gördülő aknák esnek le.", 0.8 );
			EP1_PH( PHASE_BACK, "Hátrálj a korlát mögé, az aknák veszélyesek.", 1.5 );
			EP1_NAV( "npc_rollermine", "Egy gördülő aknához vezetlek. Veszély: robbanhat." );
			EP1_PH( PHASE_PULL, "Gördülő akna magadhoz húzása jobb gombbal. Tartsd meg, ne dobd el.", 2.5 );
			EP1_DONE( "Engedd ki a gördülő aknákat" );
		}
		if ( stepId == "ep1_01_rollermine_fog" ) {
			EP1_NAV( "exit", "Vissza a lifthez vezetlek a gördülő aknával." );
			EP1_PH( PHASE_WAIT, "Liftutazás fel Alyxhoz. Tartsd az aknát.", 10.0 );
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek: tartsd felé az aknát átprogramozásra." );
			EP1_PH( PHASE_WAIT, "Várunk, amíg Alyx átprogramozza az aknát.", 8.0 );
			EP1_PH( PHASE_PUSH, "Dobd át az aknát az erőtéren bal gombbal.", 0.6 );
			EP1_PH( PHASE_WAIT, "Várunk a robbanásra és az erőtér leengedésére. Maradj távol.", 8.0 );
			EP1_DONE( "Vidd a gördülő aknát Alyxhoz" );
		}
		if ( stepId == "ep1_01_stalker_szoba" ) {
			EP1_NAV( "npc_alyx", "Át a stalkerek szobáján Alyx után vezetlek." );
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva át a lezuhant törmelék alatt.", 3.0 );
			EP1_NAV( "exit", "Fel a lépcsőkön a kijárat felé vezetlek." );
			EP1_DONE( "Át a stalkerek szobáján" );
		}
		if ( stepId == "ep1_01_energia_hid" ) {
			EP1_ANN( "Veszély: energia-híd és instabil szerkezet mellette. Csak csendes időszakban sprintelünk." );
			EP1_PH( PHASE_WAIT, "Várunk, amíg az instabil szerkezet elcsendesedik.", 6.0 );
			EP1_PH( PHASE_SPRINT_FORWARD, "Sprint át az energia-hídon.", 3.0 );
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek a híd túloldalán." );
			EP1_DONE( "Át az energia-hídon" );
		}
		if ( stepId == "ep1_01_szuper_gravgun" ) {
			EP1_NAV( "npc_alyx", "Alyx után a fegyverelkobzó szobákba vezetlek." );
			EP1_PH( PHASE_WAIT, "Várunk: a gravitációs fegyver szuperfeltöltést kap. Ettől ellenséget is húzhatsz és dobhatsz.", 12.0 );
			EP1_NAV( "exit", "A következő pályaszakasz felé vezetlek Alyx után." );
			EP1_DONE( "A gravitációs fegyver feltöltődik" );
		}
		// Energia-gömbös hidak és mag: közös minta.
		if ( stepId == "ep1_02_elso_hid" || stepId == "ep1_02_masodik_hid" ||
			stepId == "ep1_02_harmadik_hid" || stepId == "ep1_03_hidak" ||
			stepId == "ep1_03_mag_leallitas" ) {
			EP1_ANN( "Támpont: energiavezeték és piros fényű tápegység. Veszély: szakadék, katonák, gránátok." );
			EP1_NAV( "energy_orb", "Energia-gömbhöz vezetlek a vezetékben." );
			EP1_PH( PHASE_PULL, "Energia-gömb kihúzása jobb gombbal.", 2.0 );
			EP1_ANN( "Most a tápegység felé fordulj: V szkenner és O akadály segít. Üveg mögötti tápegységbe pattintva kell lőni." );
			EP1_PH( PHASE_PUSH, "Energia-gömb kilövése a tápegységbe bal gombbal. Ha mellé megy, B újra húz és lő.", 0.6 );
			EP1_PH( PHASE_PULL, "Újabb energia-gömb húzása, ha második tápegység is kell.", 2.0 );
			EP1_PH( PHASE_PUSH, "Második gömb kilövése.", 0.6 );
			EP1_ANN( "Harcban T célpont, K harcsegítség. Gránátfigyelmeztetésnél azonnal hátrálj." );
			EP1_DONE( "Energia-gömb és híd" );
		}
		if ( stepId == "ep1_02_katonak" || stepId == "ep1_03_bejarat_harc" ||
			stepId == "ep1_03_vezerlo1" || stepId == "ep1_03_vezerlo2" ||
			stepId == "ep1_03_elitek" ) {
			EP1_ANN( "Harc: katonák támadnak. Alyx fedez. T célpontot rögzít, K harcsegítség, H életerő. Gránátnál hátrálj." );
			EP1_NAV( "charger", "Ha sérültél, töltőállomáshoz vezetlek; ha nincs, B továbblép." );
			EP1_PH( PHASE_USE, "Töltőállomás használata E-t nyomva tartva.", 2.0 );
			EP1_DONE( "Harc katonákkal" );
		}
		if ( stepId == "ep1_02_parkany" ) {
			EP1_PH( PHASE_JUMP_FORWARD, "Ugrás át a párkány résén. Szakadék alattad.", 0.9 );
			EP1_PH( PHASE_WAIT, "Várunk fedezékben a lezuhanó szállítóhajóra.", 8.0 );
			EP1_NAV( "npc_alyx", "A zárt ajtóhoz vezetlek, Alyx kinyitja." );
			EP1_PH( PHASE_WAIT, "Várunk Alyx ajtónyitására.", 8.0 );
			EP1_DONE( "Párkány és lezuhant szállítóhajó" );
		}
		if ( stepId == "ep1_02b_lift_inditas" || stepId == "ep1_02b_masodik_allomas" ||
			stepId == "ep1_02b_harmadik_allomas" ) {
			EP1_ANN( "Támpont: lift, energiavezeték, tápegység. Akadály lehet konzol, monitor vagy üvegfal." );
			EP1_NAV( "movable", "Az utat elzáró konzolhoz vagy monitorhoz vezetlek, ha van." );
			EP1_PH( PHASE_PULL, "Akadály lehúzása jobb gombbal.", 2.0 );
			EP1_NAV( "energy_orb", "Energia-gömbhöz vezetlek." );
			EP1_PH( PHASE_PULL, "Energia-gömb kihúzása jobb gombbal.", 2.0 );
			EP1_PH( PHASE_PUSH, "Gömb kilövése a tápegységbe, üveg esetén pattintva. B újrapróbálja.", 0.6 );
			EP1_ANN( "Stalker esetén gömbökkel lődd, T célpontot rögzít." );
			EP1_DONE( "Lift indítása energia-gömbbel" );
		}
		if ( stepId == "ep1_02b_tormelek" ) {
			EP1_ANN( "Veszély: nagy törmelék zuhan a liftre felülről. Nézz fel, húzd magadhoz, dobd el oldalra." );
			EP1_NAV( "movable", "A zuhanó törmelékhez vezetlek." );
			EP1_PH( PHASE_PULL, "Törmelék magadhoz húzása jobb gombbal.", 2.0 );
			EP1_PH( PHASE_PUSH, "Törmelék eldobása oldalra bal gombbal.", 0.6 );
			EP1_PH( PHASE_PULL, "Következő törmelék húzása.", 2.0 );
			EP1_PH( PHASE_PUSH, "Következő törmelék eldobása.", 0.6 );
			EP1_DONE( "Védd a liftet a törmeléktől" );
		}
		if ( stepId == "ep1_02b_kiszallas" ) {
			EP1_PH( PHASE_WAIT, "Várunk Alyx jelzésére és a lift megállására.", 8.0 );
			EP1_PH( PHASE_SPRINT_FORWARD, "Sprint ki a rövid járdára, törmelék veszélye miatt.", 3.0 );
			EP1_NAV( "npc_alyx", "Alyx után a fehér jelű falhoz vezetlek." );
			EP1_DONE( "Szállj ki a liftből" );
		}
		if ( stepId == "ep1_03_lift_alyx" || stepId == "ep1_03_alyx_ujra" ||
			stepId == "ep1_03_lift_le" ) {
			EP1_NAV( "charger", "Töltőállomáshoz vezetlek, ha a közelben van." );
			EP1_PH( PHASE_USE, "Töltés E-t nyomva tartva, H ellenőrzi.", 2.0 );
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek, ő nyitja az ajtót vagy liftet." );
			EP1_PH( PHASE_WAIT, "Várunk Alyxra és a liftre.", 12.0 );
			EP1_DONE( "Alyxszal tovább" );
		}
		if ( stepId == "ep1_03_stalkerek" ) {
			EP1_ANN( "Harc: két stalker a mag körül. Lézerük veszélyes. Energia-gömbbel lőj, vagy húzd magadhoz őket." );
			EP1_NAV( "energy_orb", "Energia-gömbhöz vezetlek." );
			EP1_PH( PHASE_PULL, "Energia-gömb kihúzása.", 2.0 );
			EP1_PH( PHASE_PUSH, "Gömb kilövése a stalker felé. T célpontot rögzít.", 0.6 );
			EP1_DONE( "Stalkerek a mag körül" );
		}
		if ( stepId == "ep1_03_panel_akna" || stepId == "ep1_03_panel_akna2" ) {
			EP1_NAV( "movable", "A falnyílást fedő fémlemezhez vezetlek." );
			EP1_PH( PHASE_PULL, "Fémlemez lehúzása jobb gombbal, tartsd pajzsként magad előtt.", 2.0 );
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva át a nyíláson és le az aknában, a lemez véd.", 4.0 );
			EP1_PH( PHASE_JUMP_DOWN, "Leereszkedés az akna végén.", 0.9 );
			EP1_ANN( "Ha a lemez elakadt: B újra húz, O akadályt mond." );
			EP1_DONE( "Fémlemez pajzsként" );
		}
		if ( stepId == "ep1_03_forgo_karok" ) {
			EP1_ANN( "Veszély: forgó karok a mag körül, szakadék alattad. Időzítés kell." );
			EP1_NAV( "exit", "A korláthoz, a kijárat felé vezetlek." );
			EP1_PH( PHASE_JUMP_FORWARD, "Ugrás a korlátra, majd a forgó karra, amikor alá kerül.", 0.9 );
			EP1_PH( PHASE_WAIT, "Utazás a forgó karon. Ne mozogj feleslegesen.", 8.0 );
			EP1_PH( PHASE_JUMP_FORWARD, "Ugrás át a túloldali platformra.", 0.9 );
			EP1_DONE( "Át a forgó karokon" );
		}
		if ( stepId == "ep1_04_menekules" ) {
			EP1_PH( PHASE_SPRINT_FORWARD, "Sprint a folyosón át az ajtón.", 3.0 );
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek a sarokba, ő bezárja az ajtót." );
			EP1_DONE( "Menekülés a folyosón" );
		}
		if ( stepId == "ep1_04_rollerminek" ) {
			EP1_ANN( "Veszély: gördülő aknák és katonák. Alyx átprogramozza az aknákat." );
			EP1_NAV( "npc_rollermine", "Gördülő aknához vezetlek." );
			EP1_PH( PHASE_PULL, "Akna magadhoz húzása jobb gombbal.", 2.0 );
			EP1_NAV( "npc_alyx", "Alyx felé tartva hozzá vezetlek átprogramozásra." );
			EP1_PH( PHASE_WAIT, "Várunk átprogramozásra, majd tedd le az aknát.", 8.0 );
			EP1_PH( PHASE_DROP, "Akna letétele.", 0.6 );
			EP1_PH( PHASE_WAIT, "Várunk fedezékben a robbanásokra.", 10.0 );
			EP1_DONE( "Gördülő aknák átprogramozása" );
		}
		if ( stepId == "ep1_04_vonat" ) {
			EP1_NAV( "train", "Támpont: Alyx által kinyitott vonatkocsi. Ajtajához vezetlek." );
			EP1_PH( PHASE_USE, "Szállj fel a vonatra E-vel, menj a kocsi végébe Alyxhoz.", 0.8 );
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek a kocsiban." );
			EP1_PH( PHASE_WAIT, "Várunk: a vonat elindul, majd kisiklik. Kapaszkodj, ne szállj ki.", 25.0 );
			EP1_DONE( "Szállj fel a vonatra" );
		}
		if ( stepId == "ep1_04_alyx_kiszabaditas" ) {
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva hátra a ferde kocsiban Alyx felé.", 3.0 );
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek, kapszula van rajta." );
			EP1_PH( PHASE_PULL, "Stalker-kapszula lehúzása Alyxról jobb gombbal.", 2.5 );
			EP1_PH( PHASE_PUSH, "Ajtó kilökése bal gombbal.", 0.6 );
			EP1_PH( PHASE_JUMP_DOWN, "Leereszkedés a kocsiból.", 0.9 );
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva át a törmelék lyukán.", 3.0 );
			EP1_DONE( "Szabadítsd ki Alyxot" );
		}
		if ( stepId == "ep1_c17_eroer" ) {
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek az erőterhez. Veszély: erőtér, ne menj bele." );
			EP1_PH( PHASE_WAIT, "Várunk, amíg Alyx leengedi az erőteret.", 10.0 );
			EP1_DONE( "Alyx leengedi az erőteret" );
		}
		if ( stepId == "ep1_c17_zombik1" || stepId == "ep1_c17_sotet_alagut" ) {
			EP1_PH( PHASE_FLASHLIGHT, "Zseblámpa bekapcsolása. Világíts a zombikra, Alyx lelövi őket.", 0.8 );
			EP1_ANN( "Harc sötétben: T célpont, K harcsegítség, H életerő. A zseblámpa energiája fogy, időnként kapcsold ki F-fel." );
			EP1_NAV( "npc_alyx", "Alyx közelében maradva vezetlek tovább." );
			EP1_DONE( "Zombik sötétben" );
		}
		if ( stepId == "ep1_c17_hopperek" ) {
			EP1_ANN( "Veszély: hopper aknák robbannak, ha közel mész. Gravitációs fegyverrel húzd el őket." );
			EP1_NAV( "npc_mine", "Hopper aknához vezetlek óvatosan." );
			EP1_PH( PHASE_PULL, "Hopper akna magadhoz húzása jobb gombbal.", 2.0 );
			EP1_PH( PHASE_DROP, "Akna letétele biztonságos helyen.", 0.6 );
			EP1_DONE( "Hopper aknák" );
		}
		if ( stepId == "ep1_c17_szellozo" ) {
			EP1_NAV( "movable", "A szellőzőrácshoz és hordóhoz vezetlek." );
			EP1_PH( PHASE_PULL, "Rács lehúzása jobb gombbal.", 2.0 );
			EP1_PH( PHASE_CROUCH_FORWARD, "Guggolva be a szellőzőaknába és előre.", 4.0 );
			EP1_NAV( "ladder", "A fokokhoz, létrához vezetlek." );
			EP1_PH( PHASE_CLIMB, "Mászás fel a fokokon.", 3.0 );
			EP1_PH( PHASE_JUMP_DOWN, "Leereszkedés a túloldalon. Fejrágó lehet lent.", 0.9 );
			EP1_DONE( "Szellőzőakna" );
		}
		if ( stepId == "ep1_c17_fegyverek" ) {
			EP1_NAV( "weapon_pistol", "Támpont: kerítés mögötti pisztoly és sörétes puska. Hozzájuk vezetlek." );
			EP1_PH( PHASE_PULL, "Fegyver kihúzása a kerítésen át jobb gombbal.", 2.0 );
			EP1_PH( PHASE_USE, "Fegyver felvétele E-vel.", 0.8 );
			EP1_NAV( "weapon_shotgun", "A sörétes puskához vezetlek." );
			EP1_PH( PHASE_PULL, "Sörétes puska kihúzása jobb gombbal.", 2.0 );
			EP1_PH( PHASE_USE, "Sörétes puska felvétele E-vel.", 0.8 );
			EP1_DONE( "Pisztoly és sörétes puska" );
		}
		if ( stepId == "ep1_c17_lakat" ) {
			EP1_ANN( "Akadály: lakat a kerítésajtón. Gravitációs fegyverrel nem nyitható, pisztollyal kell lelőni." );
			EP1_NAV( "movable", "A lakatos ajtóhoz vezetlek." );
			EP1_ANN( "T célpontot rögzít, ha ellenség van; a lakatra a szkenner és O segít célozni." );
			EP1_PH( PHASE_PUSH, "Lövés a lakatra bal gombbal. Ha nem esik le, B újra lő.", 0.6 );
			EP1_PH( PHASE_USE, "Ajtó kinyitása E-vel.", 0.8 );
			EP1_DONE( "Lődd le a lakatot" );
		}
		if ( stepId == "ep1_c17_panel" ) {
			EP1_NAV( "func_button", "Az elektromos panelhez vezetlek a falon." );
			EP1_PH( PHASE_USE, "Panel használata E-vel: ajtók nyílnak, Alyx bejön.", 0.8 );
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek, újra együtt vagytok." );
			EP1_DONE( "Engedd be Alyxot" );
		}
		if ( stepId == "ep1_c17_vonat_zombine" ) {
			EP1_PH( PHASE_FLASHLIGHT, "Zseblámpa bekapcsolása a vonatkocsiban.", 0.8 );
			EP1_NAV( "npc_zombine", "Támpont: üvegfal mögötti Zombine a következő kocsiban. Óvatosan közelítek vele." );
			EP1_ANN( "Vigyázz: a Zombine élő gránátot vesz elő és az üveghez rohan. Azonnal hátrálj!" );
			EP1_PH( PHASE_BACK, "Hátrálás a kocsi bejáratához, távol a gránáttól.", 2.5 );
			EP1_PH( PHASE_WAIT, "Várunk a gránát robbanására és az üveg betörésére. A mod külön gránátfigyelmeztetést mond.", 8.0 );
			EP1_ANN( "Elérted az első Zombine-támadást. A sprint célja teljesült; továbbmenni csak a teszt után érdemes." );
			EP1_DONE( "Az első Zombine" );
		}
		if ( stepId == "ep1_c17_zombine_alagut" ) {
			EP1_PH( PHASE_FLASHLIGHT, "Zseblámpa bekapcsolása az alagútban.", 0.8 );
			EP1_ANN( "Harc: több Zombine az alagútban. T célpont távolsággal, iránnyal, életerővel. K harcsegítség. Támpont: vonatkocsi fedezék mögötted, Alyx melletted." );
			EP1_NAV( "npc_alyx", "Alyx közelében maradva vezetlek, ő lő a megvilágított Zombine-okra." );
			EP1_ANN( "Élő gránátnál azonnal hátrálj a vonatkocsihoz, vagy húzd el a gránátot jobb gombbal és dobd vissza bal gombbal." );
			EP1_DONE( "Zombine-harc az alagútban" );
		}
		if ( stepId == "ep1_c17_biztonsagos_pont" ) {
			EP1_NAV( "npc_alyx", "Alyxhoz vezetlek a biztonságos pontra, a hangyaleső-üreges terem előtt." );
			EP1_ANN( "Biztonságos végpont: ellenőrizd életerődet H-val. A sprint célja teljesült." );
			EP1_DONE( "Biztonságos pont" );
		}
		#undef EP1_NAV
		#undef EP1_PH
		#undef EP1_ANN
		#undef EP1_DONE
		out.scripted = false;
		return false;
	}

	// Szkriptelt sorok a HL2 nyitó szakasz lépéseihez, lépés-id alapján.
	inline bool ScriptedForStep( const std::string &stepId, Sequence &out )
	{
		if ( Ep1ScriptedForStep( stepId, out ) )
			return true;
		out.scripted = true;
		// Vasútállomás-kijutás rögzített célokkal (0.9.9). A
		// koordináták a felhasználói naplók entitás- és
		// játékospozícióiból származnak: utasok a peronon/csarnokban,
		// poggyászos utas az ellenőrzésnél, pályakijárat. Az utas-
		// entitás cél újratervezéskor célt váltott és bolyongást
		// okozott, ezért itt rögzített pontokra vezetünk.
		if ( stepId == "trainstation01_szallj_le" )
		{
			out.titleHu = "Szállj le a vonatról";
			out.phases.push_back( NavPos( -4886.0f, -1200.0f, -32.0f,
				"Kijutás a vonatból a peronra, rögzített célpontra "
				"vezetlek az utasok közé." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Kint vagy a peronon, az utasok között. A következő "
				"küldetéspont a csarnok." ) );
			return true;
		}
		if ( stepId == "trainstation01_csarnok" )
		{
			out.titleHu = "Menj át a pályaudvar csarnokán";
			out.phases.push_back( NavPos( -3960.0f, -1438.0f, -32.0f,
				"Át a csarnokon a forgókapuk felé, rögzített "
				"célpontra vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Átértél a csarnokon. A következő küldetéspont az "
				"ellenőrzés." ) );
			return true;
		}
		if ( stepId == "trainstation01_ellenorzes" )
		{
			out.titleHu = "Haladj az ellenőrzés felé";
			out.phases.push_back( NavPos( -3994.0f, -1689.0f, -32.0f,
				"Az ellenőrzés sorához vezetlek, rögzített "
				"célpontra." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Az ellenőrzésnél vagy. Ha egy rendőr félrehív, "
				"kövesd: ez a történet része." ) );
			return true;
		}
		if ( stepId == "trainstation01_kihallgatas" )
		{
			// A kihallgatószobába nem szabad egyenesen Barneyra
			// vezetni: zárt ajtó/fal van köztünk, a rendőr
			// szkriptje nyitja ki. Előbb az ellenőrzés pontjára
			// megyünk, ott várunk a félrehívásra, utána követjük
			// Barneyt a már nyíló ajtón át.
			out.titleHu = "A kihallgatószoba";
			out.phases.push_back( NavPos( -3994.0f, -1689.0f, -32.0f,
				"Az ellenőrzés pontjához vezetlek. Ott egy rendőr "
				"félre fog hívni: ez a történet része." ) );
			out.phases.push_back( Phase( PHASE_WAIT,
				"Várunk a rendőrre. Ha megszólít, ne ellenkezz, "
				"kövesd a folyosón. B billentyűvel továbbléphetsz, "
				"ha már elindult veled.", 20.0 ) );
			out.phases.push_back( Nav( "npc_barney",
				"Most Barneyhoz, a kihallgatószobába vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Bent vagy a kihallgatószobában. Maradj, és hallgasd "
				"végig Barneyt és Dr. Kleinert." ) );
			return true;
		}
		if ( stepId == "trainstation01_raktar_ablak" )
		{
			out.titleHu = "Ki az ablakon a raktárból";
			out.phases.push_back( Nav( "ladder",
				"Először a létrához vezetlek." ) );
			out.phases.push_back( Phase( PHASE_CLIMB,
				"Létra. Mászás a párkányra.", 3.5 ) );
			out.phases.push_back( Nav( "crate",
				"Felértél a párkányra. Most egy ládához vezetlek, azt kell az ablak alá tenni." ) );
			out.phases.push_back( Phase( PHASE_GRAB,
				"Láda megfogása. Ha a kezedben van, viszem tovább az ablak felé.", 0.6 ) );
			out.phases.push_back( Nav( "exit",
				"Ládával a kijárat, az ablak felé vezetlek." ) );
			out.phases.push_back( Phase( PHASE_DROP,
				"Láda letétele az ablak alá.", 0.6 ) );
			out.phases.push_back( Phase( PHASE_JUMP_FORWARD,
				"Ugrás fel a ládára.", 0.9 ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"A ládán állsz, az ablak előtt. Most guggolva ugrunk át az ablakon." ) );
			out.phases.push_back( Phase( PHASE_CROUCH_JUMP,
				"Guggolva ugrás az ablakon át.", 1.0 ) );
			out.phases.push_back( Phase( PHASE_JUMP_DOWN,
				"Leugrás a túloldalon.", 0.9 ) );
			out.phases.push_back( Nav( "door",
				"Lent vagy az ablak túloldalán. Fordulj jobbra: ott az ajtó, ahhoz vezetlek, ott töltődik a "
				"következő pálya." ) );
			out.phases.push_back( Phase( PHASE_USE,
				"Ajtó kinyitása.", 0.8 ) );
			return true;
		}
		if ( stepId == "trainstation02_sikátor" ||
			stepId == "trainstation02_sikator" )
		{
			out.titleHu = "A sikátor és a kerítés";
			out.phases.push_back( Nav( "crate",
				"Egy ládához vezetlek a kerítésnél." ) );
			out.phases.push_back( Phase( PHASE_JUMP_FORWARD,
				"Ugrás fel a ládára.", 0.9 ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Fent vagy a ládán." ) );
			out.phases.push_back( Phase( PHASE_JUMP_FORWARD,
				"Ugrás tovább, át a kerítésen.", 0.9 ) );
			out.phases.push_back( Phase( PHASE_JUMP_DOWN,
				"Leugrás a túloldalon.", 0.9 ) );
			out.phases.push_back( Nav( "exit",
				"A következő szakasz felé vezetlek." ) );
			return true;
		}
		if ( stepId == "trainstation02_doboz" )
		{
			out.titleHu = "A dobozos rendőr";
			out.phases.push_back( Nav( "npc_metropolice",
				"A rendőrhöz vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Vedd fel a dobozt a használat billentyűvel, és dobd "
				"a kukába. Ha nem teszed, a rendőr megüt a "
				"sokkolóbottal, de továbbmehetsz." ) );
			out.phases.push_back( Phase( PHASE_USE,
				"Doboz felvétele vagy használat.", 0.8 ) );
			return true;
		}
		if ( stepId == "trainstation04_deszkak" )
		{
			out.titleHu = "Át a deszkákon";
			out.phases.push_back( Nav( "exit",
				"A deszkák túloldala felé vezetlek, lassan, "
				"egyenesen haladva." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Átértél a deszkákon, vagy elakadtál. B billentyűvel "
				"újrapróbálhatod, G billentyűvel odavezetést kérhetsz." ) );
			return true;
		}
		if ( stepId == "trainstation04_ablak" )
		{
			out.titleHu = "Be az ablakon";
			out.phases.push_back( Nav( "exit",
				"Az ablak felé vezetlek." ) );
			out.phases.push_back( Phase( PHASE_CROUCH_JUMP,
				"Guggolva ugrás be az ablakon.", 1.0 ) );
			out.phases.push_back( Phase( PHASE_JUMP_DOWN,
				"Leugrás a szobába.", 0.9 ) );
			return true;
		}
		if ( stepId == "trainstation05_uditoautomata" )
		{
			out.titleHu = "Az üdítőautomata titkos ajtaja";
			out.phases.push_back( Nav( "vending_machine",
				"Az üdítőautomatához vezetlek, Alyx nyomában. "
				"Ez rejti Kleiner laborjának titkos bejáratát." ) );
			out.phases.push_back( Phase( PHASE_USE,
				"Üdítőautomata használata a használat billentyűvel. "
				"Alyx nyitja ki a titkos ajtót.", 1.0 ) );
			out.phases.push_back( Phase( PHASE_WAIT,
				"Várok, amíg az automata félrecsúszik és kinyílik "
				"a titkos átjáró.", 2.5 ) );
			out.phases.push_back( Nav( "npc_alyx",
				"Át a titkos átjárón, Alyx után a laborba vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Bent vagy Kleiner laborjában, Alyx közelében." ) );
			return true;
		}
		if ( stepId == "trainstation05_hev" )
		{
			// A ruha üveg mögött van: Barney nyitja ki a fülkét a
			// panellel, utána bele kell sétálni, nem E-vel felvenni.
			out.titleHu = "Vedd fel a HEV ruhát";
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Várj Barneyra: ő nyitja ki a védőruha fülkéjét. "
				"Ha a panelhez lép, a fülke ajtaja kinyílik." ) );
			out.phases.push_back( Nav( "item_suit",
				"A védőruha fülkéjéhez vezetlek." ) );
			out.phases.push_back( Phase( PHASE_CLIMB,
				"Sétálj be a fülkébe, a ruhába. Érintésre felveszed.",
				2.5 ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Ha felvetted a HEV ruhát, a mod bemondja az "
				"életerőt. Az F6 billentyű bármikor bemondja az "
				"életerőt és a páncélt. Ha nem vetted fel, B "
				"billentyűvel újrapróbálhatod." ) );
			return true;
		}
		if ( stepId == "trainstation05_teleport_elokeszites" )
		{
			out.titleHu = "A teleport előkészítése";
			out.phases.push_back( Nav( "npc_alyx",
				"Alyxhoz vezetlek a laborban." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Kleiner a teleportot készíti elő. Alyx a kamrába "
				"áll, te a kapcsolónál segítesz: a kilazult "
				"dugót vissza kell dugni az aljzatba, majd amikor "
				"Kleiner szól, a piros kapcsolót kell megnyomni." ) );
			out.phases.push_back( Nav( "func_button",
				"A kapcsolópanelhez vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"A kapcsolónál vagy. Csak akkor nyomd meg a "
				"használat billentyűvel, amikor Kleiner szól. "
				"A jelenetet a mod külön jelzi." ) );
			return true;
		}
		// 0.10.0: minden vasútállomás-lépéshez szkriptelt sor,
		// hogy a B/automission ne az általános kijárat-célra
		// fusson zárt területeken át.
		if ( stepId == "trainstation02_ter" )
		{
			out.titleHu = "Ki a térre";
			out.phases.push_back( Nav( "door",
				"A kijárati ajtóhoz vezetlek, ki a térre." ) );
			out.phases.push_back( Phase( PHASE_USE,
				"Ajtó kinyitása.", 0.8 ) );
			out.phases.push_back( Nav( "exit",
				"Át a téren a következő szakasz felé vezetlek. "
				"A rendőrök és a szkenner embereket jeleznek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"A téren vagy. A következő küldetéspont a "
				"sikátor vagy a játszótér." ) );
			return true;
		}
		if ( stepId == "trainstation02_jatszoter" )
		{
			out.titleHu = "A játszótér";
			out.phases.push_back( Nav( "exit",
				"A játszótéren át a következő kijárat felé "
				"vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Átértél a játszótéren, vagy elakadtál. B "
				"billentyűvel újrapróbálhatod, G billentyűvel "
				"odavezetést kérhetsz." ) );
			return true;
		}
		if ( stepId == "trainstation03_lepcso" )
		{
			out.titleHu = "Fel a lépcsőn";
			out.phases.push_back( Nav( "door",
				"A lépcsőház ajtajához vezetlek." ) );
			out.phases.push_back( Phase( PHASE_USE,
				"Ajtó kinyitása.", 0.8 ) );
			out.phases.push_back( Nav( "exit",
				"Fel a lépcsőn, az emelet felé vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Felértél, vagy elakadtál a lépcsőn. B "
				"billentyűvel újrapróbálhatod." ) );
			return true;
		}
		if ( stepId == "trainstation03_emelet" )
		{
			out.titleHu = "Az emeleten";
			out.phases.push_back( Nav( "door",
				"Az emeleti ajtóhoz vezetlek." ) );
			out.phases.push_back( Phase( PHASE_USE,
				"Ajtó kinyitása. Bent emberek vannak, a "
				"szkenner jelzi őket.", 0.8 ) );
			out.phases.push_back( Nav( "exit",
				"Át a lakáson a következő szakasz felé vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Átértél a lakáson, vagy elakadtál. B "
				"billentyűvel újrapróbálhatod." ) );
			return true;
		}
		if ( stepId == "trainstation03_menekules" )
		{
			out.titleHu = "Menekülés a tető felé";
			out.phases.push_back( Nav( "exit",
				"A tetőre vezető kijárat felé vezetlek. "
				"Rendőrök üldöznek, de ne állj meg." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Kint vagy a tető felé. A következő "
				"küldetéspont a tetős menekülés." ) );
			return true;
		}
		if ( stepId == "trainstation04_alyx" )
		{
			out.titleHu = "Alyx megmentése";
			out.phases.push_back( Nav( "npc_alyx",
				"Alyxhoz vezetlek. Ő ment meg a rendőröktől." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Alyx mellett vagy. Tovább követem, ha "
				"továbbindul a labor felé." ) );
			return true;
		}
		if ( stepId == "trainstation05_kovess_alyxot" )
		{
			out.titleHu = "Kövesd Alyxot a laborba";
			out.phases.push_back( Nav( "npc_alyx",
				"Alyxot követem veled a titkos átjárón át a "
				"laborba." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Alyx mellett vagy a laborban. Ha továbbindul, "
				"a G billentyű újra követi." ) );
			return true;
		}
		if ( stepId == "trainstation05_teleport" )
		{
			out.titleHu = "A teleport";
			out.phases.push_back( Nav( "npc_kleiner",
				"Kleinerhez, a teleportkamra közelébe vezetlek." ) );
			out.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Állj be a teleportkamrába, amikor Kleiner szól, "
				"és maradj nyugton. A jelenetet a mod külön "
				"jelzi. Valami el fog romlani: ez a történet "
				"része, nem a te hibád." ) );
			out.phases.push_back( Phase( PHASE_WAIT,
				"Várunk a teleport jelenetére. B billentyűvel "
				"továbbléphetsz, ha már megtörtént.", 30.0 ) );
			return true;
		}
		out.scripted = false;
		return false;
	}

	// Általános sor az akció típusa alapján, ha nincs szkriptelt sor.
	inline Sequence GenericForAction( const std::string &action,
		const std::string &targetClass, const std::string &targetName,
		const std::string &stepTitleHu )
	{
		Sequence s;
		s.scripted = false;
		s.titleHu = stepTitleHu.empty() ? "Akciósegítség" : stepTitleHu;
		std::string cls = targetClass.empty() ? "-" : targetClass;
		std::string name = targetName.empty() ? "-" : targetName;
		if ( action == "puzzle" || action == "climb" )
		{
			s.phases.push_back( Nav( cls == "-" ? "ladder" : cls,
				"A fejtörő első pontjához, létrához vagy ládához "
				"vezetlek.", name ) );
			// Ismeretlen fejtörőnél nem ugrunk vakon: szakadék lehet.
			s.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Ismeretlen fejtörő: nem ugrok vakon. O akadályt mond, V környezetet, F8 részletes segítséget ad.", 2.2 ) );
			s.phases.push_back( Nav( "exit",
				"A következő szakasz felé vezetlek." ) );
		}
		else if ( action == "use" )
		{
			s.phases.push_back( Nav( cls,
				"A használható célhoz vezetlek.", name ) );
			s.phases.push_back( Phase( PHASE_USE,
				"Szembefordulás és használat.", 0.8 ) );
		}
		else if ( action == "follow" )
		{
			s.phases.push_back( Nav( cls,
				"Akit követned kell, hozzá vezetlek.", name ) );
			s.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Mellette vagy. Tovább követem, ha továbbindul, és "
				"bemondom, hol van. A G billentyűvel leállíthatod "
				"a követést." ) );
		}
		else if ( action == "wait" )
		{
			s.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Ez jelenet vagy várakozás: nincs teendőd. A jelenet "
				"végén az F7 bemondja az új feladatot." ) );
		}
		else if ( action == "combat" )
		{
			s.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Harc következik. A T billentyű célpontot rögzít, a "
				"K billentyű a harcsegítség fokozatát váltja." ) );
		}
		else // goto és minden más
		{
			s.phases.push_back( Nav( cls,
				"A következő szakasz felé vezetlek.", name ) );
			s.phases.push_back( Phase( PHASE_USE,
				"Ha ajtó van előtted, megpróbálom kinyitni.", 0.8 ) );
		}
		return s;
	}

	// Akciósor a szkennerben kiválasztott objektumhoz (Shift+V után
	// B): embernél odavezetés és követés/megállás előtte, tárgynál
	// odavezetés és felvétel/használat, ajtónál nyitás, ellenségnél
	// megközelítés és harcsegítség-bemondás.
	inline Sequence SelectedSequence( const AccessModScan::Object &o )
	{
		Sequence s;
		s.scripted = false;
		std::string name = AccessModScan::NameHu( o );
		s.titleHu = name;
		std::string cls = o.className.empty() ? "-" : o.className;
		std::string ent = o.entityName.empty() ? "-" : o.entityName;
		int cat = AccessModScan::Categorize( o );
		if ( AccessModScan::IsPersonClass( o.className ) ||
			cat == AccessModScan::CAT_ALLY )
		{
			s.phases.push_back( Nav( cls,
				"Odavezetlek hozzá: " + name + ". Ha továbbindul, "
				"követem, és bemondom, hol van.", ent ) );
			s.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Előtte vagy: " + name + ". Tovább követem, ha "
				"továbbindul. A G billentyűvel leállíthatod." ) );
		}
		else if ( cat == AccessModScan::CAT_PICKUP )
		{
			s.phases.push_back( Nav( cls,
				"Odavezetlek a tárgyhoz: " + name + ".", ent ) );
			s.phases.push_back( Phase( PHASE_USE,
				"Felvétel: " + name + ".", 0.8 ) );
		}
		else if ( cat == AccessModScan::CAT_DOOR ||
			cat == AccessModScan::CAT_USABLE )
		{
			s.phases.push_back( Nav( cls,
				"Odavezetlek hozzá: " + name + ".", ent ) );
			s.phases.push_back( Phase( PHASE_USE,
				"Használat: " + name + ".", 0.8 ) );
		}
		else if ( cat == AccessModScan::CAT_ENEMY ||
			cat == AccessModScan::CAT_HAZARD )
		{
			// Ellenséghez nem vezetünk oda automatikusan.
			s.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Veszélyes cél kiválasztva: " + name + ". Nem megyek oda automatikusan.", 2.2 ) );
			s.phases.push_back( Phase( PHASE_ANNOUNCE,
				"Közel vagy hozzá: " + name + ". A T billentyű "
				"célpontot rögzít, a K billentyű a harcsegítség "
				"fokozatát váltja." ) );
		}
		else
		{
			s.phases.push_back( Nav( cls,
				"Odavezetlek hozzá: " + name + ".", ent ) );
			s.phases.push_back( Phase( PHASE_USE,
				"Használat vagy megfogás próbája: " + name + ".", 0.8 ) );
		}
		return s;
	}

	inline Sequence Build( const std::string &stepId,
		const std::string &action, const std::string &targetClass,
		const std::string &targetName, const std::string &stepTitleHu )
	{
		Sequence s;
		if ( ScriptedForStep( stepId, s ) )
			return s;
		return GenericForAction( action, targetClass, targetName,
			stepTitleHu );
	}

	// Sor végrehajtása: a kliens képkockánként Update()-et hív;
	// PHASE_NAV esetén odavezetést indít és NavArrived()/NavFailed()
	// hívással jelzi vissza az eredményt. B újranyomása = Skip().
	class Runner
	{
	public:
		Runner() : m_active( false ), m_index( 0 ), m_phaseSince( 0.0 ),
			m_waitingNav( false ), m_failed( false ), m_retries( 0 ) {}

		bool IsActive() const { return m_active; }
		// Volt-e sikertelen odavezetés ebben a sorban. Automission
		// ez alapján nem lép tovább úgy, mintha sikerült volna.
		bool Failed() const { return m_failed; }
		bool WaitingNav() const { return m_waitingNav; }
		size_t Index() const { return m_index; }
		size_t Count() const { return m_seq.phases.size(); }
		const Sequence &Seq() const { return m_seq; }

		std::string Start( const Sequence &seq, double now )
		{
			m_seq = seq;
			m_active = !seq.phases.empty();
			m_failed = false;
			m_retries = 0;
			m_index = 0;
			m_phaseSince = now;
			m_waitingNav = m_active &&
				seq.phases[0].kind == PHASE_NAV;
			if ( !m_active )
				return "Ehhez a feladathoz nincs akciósor.";
			char buf[1024];
			snprintf( buf, sizeof( buf ),
				"Akciósegítség indul: %s. %d rész-lépés%s. "
				"B billentyű: következő rész-lépés, G billentyű: "
				"leállítás. %s",
				seq.titleHu.c_str(), (int)seq.phases.size(),
				seq.scripted ? ", szkriptelt sor" : ", általános sor",
				seq.phases[0].announceHu.c_str() );
			return buf;
		}

		const Phase *Current() const
		{
			if ( !m_active || m_index >= m_seq.phases.size() )
				return NULL;
			return &m_seq.phases[m_index];
		}

		// Időzített fázis lejárt-e; ha igen, lép és bemondást ad.
		std::string Update( double now )
		{
			const Phase *p = Current();
			if ( !p || m_waitingNav )
				return "";
			// 0.10.0: a bemondó fázis is kivárja a maga idejét
			// (tájékozódási szünet), nem lép azonnal tovább.
			if ( p->duration > 0.0 && now - m_phaseSince >= p->duration )
				return Advance( now );
			return "";
		}

		std::string NavArrived( double now )
		{
			if ( !m_active || !m_waitingNav )
				return "";
			m_waitingNav = false;
			return Advance( now );
		}

		std::string NavFailed( double now )
		{
			if ( !m_active || !m_waitingNav )
				return "";
			// 0.10.0: egyszer újrapróbáljuk ugyanazt a rész-lépést
			// (új útvonaltervvel), nem ugrunk vakon a következőre,
			// mintha sikerült volna. Másodszorra tovább lépünk, de
			// a sor sikertelennek számít (automission nem lép
			// tovább rá).
			if ( m_retries < 1 )
			{
				++m_retries;
				m_phaseSince = now;
				m_waitingNav = true;
				const Phase *p = Current();
				return std::string(
					"Az odavezetés ehhez a rész-lépéshez nem "
					"sikerült. Új útvonallal újrapróbálom: " ) +
					( p ? p->announceHu : std::string() );
			}
			m_waitingNav = false;
			m_failed = true;
			std::string msg = Advance( now );
			return "Az odavezetés ehhez a rész-lépéshez másodszorra "
				"sem sikerült. Nem állítom, hogy kész: a következő "
				"rész-lépéssel próbálkozom, B billentyűvel "
				"újraindíthatod a sort. " + msg;
		}

		// B újranyomása: ugrás a következő rész-lépésre.
		std::string Skip( double now )
		{
			if ( !m_active )
				return "";
			m_waitingNav = false;
			return Advance( now );
		}

		std::string Stop()
		{
			if ( !m_active )
				return "";
			m_active = false;
			m_waitingNav = false;
			return "Akciósegítség leállítva.";
		}

	private:
		std::string Advance( double now )
		{
			m_retries = 0;
			++m_index;
			m_phaseSince = now;
			if ( m_index >= m_seq.phases.size() )
			{
				m_active = false;
				m_waitingNav = false;
				return "Akciósor vége: " + m_seq.titleHu +
					". Az F7 billentyű bemondja az aktuális feladatot, "
					"a G billentyű odavezetést indít.";
			}
			const Phase &p = m_seq.phases[m_index];
			m_waitingNav = p.kind == PHASE_NAV;
			char buf[1024];
			snprintf( buf, sizeof( buf ), "%d. rész-lépés a %d-ból. %s",
				(int)m_index + 1, (int)m_seq.phases.size(),
				p.announceHu.c_str() );
			return buf;
		}

		Sequence m_seq;
		bool m_active;
		size_t m_index;
		double m_phaseSince;
		bool m_waitingNav;
		bool m_failed;
		int m_retries;
	};
}
