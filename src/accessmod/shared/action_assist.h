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
		PHASE_ANNOUNCE     // csak bemondás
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

	// Szkriptelt sorok a HL2 nyitó szakasz lépéseihez, lépés-id alapján.
	inline bool ScriptedForStep( const std::string &stepId, Sequence &out )
	{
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
			s.phases.push_back( Phase( PHASE_CLIMB,
				"Mászás vagy felugrás próbája.", 2.5 ) );
			s.phases.push_back( Phase( PHASE_JUMP_FORWARD,
				"Ugrás előre a következő pontra.", 0.9 ) );
			s.phases.push_back( Phase( PHASE_JUMP_DOWN,
				"Leugrás a túloldalon.", 0.9 ) );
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
			s.phases.push_back( Nav( cls,
				"Megközelítem: " + name + ". Vigyázz, veszélyes.", ent ) );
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
