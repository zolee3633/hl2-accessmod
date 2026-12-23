// Objektumszkenner motorfüggetlen logikája.
//
// A felhasználó billentyűparanccsal (alapból V) áttekintést kér a
// környezetéről: kategóriánként a legfontosabb közeli objektumokat.
// Shift+V a következő objektumra lép körbejárva, külön parancs (alapból
// N) a kategóriaszűrőt váltja (minden / társak / ellenségek / ajtók /
// használható tárgyak / felvehető tárgyak / veszélyek / küldetéscél).
// Minden bemondás magyarul történik: név, távolság méterben, irány
// (8 irány + óralap), jelentős magasságkülönbség esetén az is.
//
// Ez a fejléc nem függ a Source motortól: a szerver küldi a közeli
// entitások pillanatképét (osztály, név, távolság, irány, magasság-
// különbség, viszony, láthatóság), a kliens itt kategorizál, rendez és
// fogalmazza meg a bemondást. Így Linuxon is tesztelhető.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "targeting.h"

namespace AccessModScan
{
	enum Category
	{
		CAT_OBJECTIVE = 0, // küldetéscél (az aktuális lépés célja)
		CAT_HAZARD,        // veszély: robbanó hordó, lövegtorony, akna
		CAT_ENEMY,         // ellenségek
		CAT_ALLY,          // társak: Alyx, Barney, civilek
		CAT_DOOR,          // ajtók, átjárók
		CAT_USABLE,        // kapcsolók, töltőállomások, használható tárgyak
		CAT_PICKUP,        // felvehető: életerő, lőszer, fegyver
		CAT_OBSTACLE,      // akadályok: láda, hordó, kerítés, falrész
		CAT_UNKNOWN,       // besorolatlan (szűrőben csak "minden" alatt látszik)
		CAT_COUNT
	};

	// Szűrő: -1 = minden kategória, egyébként egy Category érték.
	const int FILTER_ALL = -1;

	inline const char *CategoryNameHu( int category )
	{
		switch ( category )
		{
		case CAT_OBJECTIVE: return "küldetéscél";
		case CAT_HAZARD: return "veszélyek";
		case CAT_ENEMY: return "ellenségek";
		case CAT_ALLY: return "emberek";
		case CAT_DOOR: return "ajtók";
		case CAT_USABLE: return "használható tárgyak";
		case CAT_PICKUP: return "felvehető tárgyak";
		case CAT_OBSTACLE: return "akadályok";
		default: return "egyéb";
		}
	}

	inline const char *FilterNameHu( int filter )
	{
		if ( filter == FILTER_ALL )
			return "minden";
		return CategoryNameHu( filter );
	}

	struct Object
	{
		int id;                 // entitásindex (entindex)
		std::string className;  // pl. npc_alyx, prop_door_rotating
		std::string entityName; // térképbeli név, ha van
		std::string modelName;  // modellnév (robbanó hordó felismeréséhez)
		int health;
		int maxHealth;
		float distanceMeters;
		float bearingDeg;       // nézési irányhoz képest: 0 = előtted,
		                        // pozitív = jobbra, -180..180
		float heightDiffMeters; // pozitív = fölötted, negatív = alattad
		bool visible;           // rálátás (szerveroldali FVisible)
		bool hostile;           // ellenséges viszony a játékoshoz
		bool friendly;          // baráti viszony
		bool attacking;         // jelenleg a játékost támadja
		bool missionObjective;  // az aktuális küldetéslépés célja
		float pos[3];           // pozíció (odavezetési célként is használható)

		Object()
			: id( -1 ), health( 0 ), maxHealth( 0 ), distanceMeters( 0.0f ),
			  bearingDeg( 0.0f ), heightDiffMeters( 0.0f ), visible( false ),
			  hostile( false ), friendly( false ), attacking( false ),
			  missionObjective( false )
		{
			pos[0] = pos[1] = pos[2] = 0.0f;
		}
	};

	inline bool StartsWithStr( const std::string &s, const char *prefix )
	{
		size_t n = 0;
		while ( prefix[n] )
			++n;
		return s.size() >= n && s.compare( 0, n, prefix ) == 0;
	}

	inline bool ContainsStr( const std::string &s, const char *part )
	{
		return s.find( part ) != std::string::npos;
	}

	inline std::string LowerStr( std::string s )
	{
		for ( size_t i = 0; i < s.size(); ++i )
			if ( s[i] >= 'A' && s[i] <= 'Z' )
				s[i] = (char)( s[i] - 'A' + 'a' );
		return s;
	}

	// Üdítőautomata felismerése osztálytól függetlenül, modell- és
	// entitásnév alapján. A HL2-ben a szokásos automata prop_physics
	// (models/props_c17/vendingmachinesoda01a.mdl), Kleiner laborjának
	// titkos ajtaja pedig ajtóosztályú változatként is előfordulhat;
	// ezért nem elég az osztálynév, a modell dönt.
	inline bool IsVendingMachine( const Object &o )
	{
		std::string model = LowerStr( o.modelName );
		std::string name = LowerStr( o.entityName );
		std::string cls = LowerStr( o.className );
		return ContainsStr( model, "vendingmachine" ) ||
			ContainsStr( model, "vending_machine" ) ||
			ContainsStr( model, "soda_machine" ) ||
			ContainsStr( name, "vending" ) ||
			ContainsStr( name, "soda_machine" ) ||
			cls == "vending_machine" || cls == "uditoautomata";
	}

	// Veszélyes osztályok/modell: robbanó hordó, lövegtorony, akna,
	// gránát, tűz. A lövegtorony célzásnál ellenség, szkennerben
	// veszélyként hangsúlyosabb.
	inline bool IsHazard( const Object &o )
	{
		const std::string &c = o.className;
		if ( c == "npc_turret_floor" || c == "npc_turret_ceiling" ||
			c == "npc_turret_ground" || c == "npc_rollermine" ||
			c == "npc_grenade_frag" || c == "prop_combine_ball" || c == "env_fire" ||
			c == "prop_physics_explosive" || c == "func_tank" ||
			c == "npc_mine" )
			return true;
		if ( ContainsStr( o.modelName, "explosive" ) ||
			ContainsStr( o.modelName, "oildrum" ) ||
			ContainsStr( o.modelName, "barrel" ) )
			return true;
		return false;
	}

	inline bool IsDoorClass( const std::string &c )
	{
		return StartsWithStr( c, "prop_door" ) || StartsWithStr( c, "func_door" );
	}

	inline bool IsUsableClass( const std::string &c )
	{
		return StartsWithStr( c, "func_button" ) ||
			StartsWithStr( c, "func_rot_button" ) ||
			c == "item_healthcharger" || c == "item_suitcharger" ||
			c == "func_recharge" || c == "func_healthcharger" ||
			c == "func_useableladder" || c == "func_ladder" ||
			c == "prop_vehicle_jeep" || c == "prop_vehicle_airboat" ||
			c == "prop_vehicle_prisoner_pod" || c == "func_tank" ||
			StartsWithStr( c, "prop_thumper" ) || c == "item_ammo_crate";
	}

	// Gravitacios fegyverrel mozgathato targyak (hordo, lada, deszka).
	inline bool IsMovableProp( const std::string &c )
	{
		return c == "prop_physics" || c == "prop_physics_multiplayer" ||
			c == "prop_physics_respawnable" ||
			StartsWithStr( c, "prop_physics_" );
	}

	// Akadályosztályok: statikus/fizikai tárgyak és szerkezetek,
	// amelyeknek nekimehet a játékos (láda, kerítés, falrész).
	inline bool IsObstacleClass( const std::string &c )
	{
		return c == "prop_static" || c == "prop_dynamic" ||
			c == "prop_dynamic_override" || c == "func_brush" ||
			c == "func_wall" || c == "func_illusionary" ||
			IsMovableProp( c );
	}

	inline bool IsPickupClass( const std::string &c )
	{
		if ( c == "item_healthcharger" || c == "item_suitcharger" ||
			c == "item_ammo_crate" )
			return false; // falra szerelt töltő/ládak: használható
		return StartsWithStr( c, "item_" ) || StartsWithStr( c, "weapon_" ) ||
			StartsWithStr( c, "ammo_" );
	}

	// Ember-e az objektum (civil, rendőr, Alyx, Barney, Kleiner,
	// Combine katona stb.)? A V áttekintésben az emberek kiemelt,
	// elsőként bemondott csoportot kapnak, és a pillanatkép
	// korlátja sem szoríthatja ki őket.
	inline bool IsPersonClass( const std::string &c )
	{
		return c == "npc_citizen" || c == "npc_alyx" ||
			c == "npc_barney" || c == "npc_kleiner" ||
			c == "npc_eli" || c == "npc_mossman" ||
			c == "npc_breen" || c == "npc_gman" ||
			c == "npc_monk" || c == "npc_odessa" ||
			c == "npc_magnusson" || c == "npc_fisherman" ||
			c == "npc_metropolice" || c == "npc_combine_s" ||
			c == "npc_combine_elite" || c == "npc_stalker" || c == "npc_zombine" || c == "npc_dog";
	}

	// Kliensoldali hálózati osztálynév (pl. CNPC_Alyx) és modellnév
	// leképezése a szerveroldali osztálynévre (npc_alyx), hogy a
	// kliens entitáslistából gyűjtött szkenner-pillanatkép ugyanazt
	// a szótárat használhassa, mint a szerveroldali. A modellnév
	// tartalék: az emberek modellje (alyx.mdl, barney.mdl,
	// kleiner.mdl, citizen, police, combine_soldier) akkor is
	// azonosít, ha a hálózati név ismeretlen.
	inline std::string NormalizeClientClassName(
		const std::string &networkName, const std::string &modelName )
	{
		std::string model;
		for ( size_t i = 0; i < modelName.size(); ++i )
		{
			char ch = modelName[i];
			model += ( ch >= 'A' && ch <= 'Z' ) ? (char)( ch - 'A' + 'a' ) : ch;
		}
		if ( ContainsStr( model, "alyx" ) ) return "npc_alyx";
		if ( ContainsStr( model, "barney" ) ) return "npc_barney";
		if ( ContainsStr( model, "kleiner" ) ) return "npc_kleiner";
		if ( ContainsStr( model, "eli" ) && ContainsStr( model, "humans" ) )
			return "npc_eli";
		if ( ContainsStr( model, "mossman" ) ) return "npc_mossman";
		if ( ContainsStr( model, "breen" ) ) return "npc_breen";
		if ( ContainsStr( model, "gman" ) ) return "npc_gman";
		if ( ContainsStr( model, "monk" ) || ContainsStr( model, "grigori" ) )
			return "npc_monk";
		if ( ContainsStr( model, "police" ) || ContainsStr( model, "metrocop" ) )
			return "npc_metropolice";
		if ( ContainsStr( model, "combine_soldier" ) ||
			ContainsStr( model, "combine_super_soldier" ) )
			return "npc_combine_s";
		if ( ContainsStr( model, "citizen" ) || ContainsStr( model, "refugee" ) )
			return "npc_citizen";
		if ( ContainsStr( model, "zombine" ) ) return "npc_zombine";
		if ( ContainsStr( model, "combine_super_soldier" ) || ContainsStr( model, "combine_elite" ) ) return "npc_combine_elite";
		if ( ContainsStr( model, "zombie" ) ) return "npc_zombie";
		if ( ContainsStr( model, "headcrab" ) ) return "npc_headcrab";
		if ( ContainsStr( model, "vendingmachine" ) ||
			ContainsStr( model, "vending_machine" ) ||
			ContainsStr( model, "soda_machine" ) )
			return "vending_machine";
		if ( ContainsStr( model, "hev" ) || ContainsStr( model, "suit" ) )
			return "item_suit";
		struct Map { const char *net; const char *cls; };
		static const Map kMap[] = {
			{ "CNPC_Alyx", "npc_alyx" }, { "CNPC_Barney", "npc_barney" },
			{ "CNPC_Kleiner", "npc_kleiner" }, { "CNPC_Eli", "npc_eli" },
			{ "CNPC_Mossman", "npc_mossman" }, { "CNPC_Breen", "npc_breen" },
			{ "CNPC_GMan", "npc_gman" }, { "CNPC_Monk", "npc_monk" },
			{ "CNPC_Citizen", "npc_citizen" },
			{ "CNPC_Metropolice", "npc_metropolice" },
			{ "CNPC_CombineS", "npc_combine_s" }, { "CNPC_CombineElite", "npc_combine_elite" }, { "CNPC_Zombine", "npc_zombine" },
			{ "CNPC_Zombie", "npc_zombie" },
			{ "CNPC_Headcrab", "npc_headcrab" },
			{ "CNPC_FastZombie", "npc_fastzombie" },
			{ "CNPC_PoisonZombie", "npc_poisonzombie" },
			{ "CNPC_Antlion", "npc_antlion" },
			{ "CNPC_AntlionGuard", "npc_antlionguard" },
			{ "CNPC_Manhack", "npc_manhack" },
			{ "CNPC_RollerMine", "npc_rollermine" },
			{ "CNPC_TurretFloor", "npc_turret_floor" },
			{ "CNPC_TurretCeiling", "npc_turret_ceiling" },
			{ "CNPC_TurretGround", "npc_turret_ground" },
			{ "CNPC_Vortigaunt", "npc_vortigaunt" },
			{ "CNPC_Dog", "npc_dog" }, { "CNPC_Stalker", "npc_stalker" },
			{ "CNPC_Crow", "npc_crow" }, { "CNPC_Pigeon", "npc_pigeon" },
			{ "CNPC_Seagull", "npc_seagull" },
			{ "CPhysicsProp", "prop_physics" },
			{ "CPhysicsPropMultiplayer", "prop_physics_multiplayer" },
			{ "CDynamicProp", "prop_dynamic" },
			{ "CPropDoorRotating", "prop_door_rotating" },
			{ "CBaseDoor", "func_door" },
			{ "CItem_HealthKit", "item_healthkit" },
			{ "CItem_HealthVial", "item_healthvial" },
			{ "CItem_Battery", "item_battery" },
			{ "CItem_Suit", "item_suit" },
			{ "CItem_AmmoCrate", "item_ammo_crate" },
			{ "CHealthCharger", "item_healthcharger" },
			{ "CSuitCharger", "item_suitcharger" },
			{ "CWeaponCrowbar", "weapon_crowbar" },
			{ "CWeaponPhysCannon", "weapon_physcannon" },
			{ "CWeaponPistol", "weapon_pistol" },
			{ "CWeapon357", "weapon_357" },
			{ "CWeaponSMG1", "weapon_smg1" },
			{ "CWeaponAR2", "weapon_ar2" },
			{ "CWeaponShotgun", "weapon_shotgun" },
			{ "CWeaponCrossbow", "weapon_crossbow" },
			{ "CWeaponFrag", "weapon_frag" },
			{ "CWeaponRPG", "weapon_rpg" },
			{ "CWeaponBugBait", "weapon_bugbait" },
			{ "CWeaponStunStick", "weapon_stunstick" },
			{ "CWeaponAlyxGun", "weapon_alyxgun" },
			{ "CPropVehicleJeep", "prop_vehicle_jeep" },
			{ "CPropAirboat", "prop_vehicle_airboat" },
		};
		for ( size_t i = 0; i < sizeof( kMap ) / sizeof( kMap[0] ); ++i )
			if ( networkName == kMap[i].net )
				return kMap[i].cls;
		// Általános tartalék: CNPC_X -> npc_x, CItem_X -> item_x,
		// CWeaponX -> weapon_x (kisbetűsítve).
		std::string lower;
		for ( size_t i = 0; i < networkName.size(); ++i )
		{
			char ch = networkName[i];
			lower += ( ch >= 'A' && ch <= 'Z' ) ? (char)( ch - 'A' + 'a' ) : ch;
		}
		if ( StartsWithStr( lower, "cnpc_" ) )
			return "npc_" + lower.substr( 5 );
		if ( StartsWithStr( lower, "citem_" ) )
			return "item_" + lower.substr( 6 );
		if ( StartsWithStr( lower, "cweapon" ) && lower.size() > 7 )
			return "weapon_" + lower.substr( 7 );
		if ( StartsWithStr( lower, "cammo" ) && lower.size() > 5 )
			return "ammo_" + lower.substr( 5 );
		return lower;
	}

	// Kategorizálás. A küldetéscél mindent felülír (Alyx is célként
	// jelenik meg, ha őt kell követni), utána veszély, ellenség, társ,
	// ajtó, használható, felvehető. Ismeretlen NPC viszony alapján dől el.
	inline int Categorize( const Object &o )
	{
		if ( o.missionObjective )
			return CAT_OBJECTIVE;
		if ( IsHazard( o ) )
			return CAT_HAZARD;
		const std::string &c = o.className;
		bool isNpc = StartsWithStr( c, "npc_" );
		if ( isNpc && ( o.hostile || AccessModTarget::IsHostileClass( c ) ) &&
			!AccessModTarget::IsFriendlyClass( c ) )
			return CAT_ENEMY;
		if ( isNpc && ( o.friendly || AccessModTarget::IsFriendlyClass( c ) ) )
			return CAT_ALLY;
		if ( IsVendingMachine( o ) )
			return CAT_USABLE;
		if ( IsDoorClass( c ) )
			return CAT_DOOR;
		if ( IsUsableClass( c ) )
			return CAT_USABLE;
		if ( IsPickupClass( c ) || ContainsStr( o.modelName, "hev" ) )
			return CAT_PICKUP;
		if ( IsObstacleClass( c ) )
			return CAT_OBSTACLE;
		if ( isNpc )
			return o.hostile ? CAT_ENEMY : CAT_ALLY;
		return CAT_UNKNOWN;
	}

	// Szűrésre érdemes-e egyáltalán (technikai entitások kizárása).
	// A szerver ugyanezt használja gyűjtéskor, hogy ne küldjön zajt.
	inline bool IsInteresting( const Object &o )
	{
		const std::string &c = o.className;
		if ( c.empty() || c == "player" || c == "worldspawn" )
			return false;
		if ( c == "npc_alyx" || c == "npc_barney" ||
			c == "npc_kleiner" || c == "npc_dog" )
			return true; // történeti társ egészségértéktől függetlenül
		if ( StartsWithStr( c, "npc_" ) )
			return o.health > 0; // halott NPC nem érdekes
		if ( IsVendingMachine( o ) || IsHazard( o ) || IsDoorClass( c ) ||
			IsUsableClass( c ) ||
			IsPickupClass( c ) || IsObstacleClass( c ) )
			return true;
		return o.missionObjective || c == "prop_combine_ball" || c == "func_tracktrain" || c == "npc_mine";
	}

	// Magyar névszótár. NPC-knél a célzás szótárát használjuk újra,
	// hogy ugyanaz a szereplő mindenhol ugyanúgy hangozzon.
	inline std::string NameHu( const Object &o )
	{
		const std::string &c = o.className;
		if ( StartsWithStr( c, "npc_" ) )
		{
			AccessModTarget::Candidate cand;
			cand.className = c;
			std::string name = AccessModTarget::NameHu( cand );
			if ( name != c )
				return name;
			if ( c == "npc_kleiner" ) return "Dr. Kleiner";
			if ( c == "npc_eli" ) return "Eli";
			if ( c == "npc_mossman" ) return "Dr. Mossman";
			if ( c == "npc_breen" ) return "Dr. Breen";
			if ( c == "npc_gman" ) return "G-Man";
			if ( c == "npc_monk" ) return "Grigori atya";
			if ( c == "npc_odessa" ) return "Odessa ezredes";
			if ( c == "npc_magnusson" ) return "Dr. Magnusson";
			if ( c == "npc_fisherman" ) return "halász";
			if ( c == "npc_grenade_frag" ) return "gránát";
			if ( c == "npc_antlionguard" ) return "antlion őr";
			if ( c == "npc_crow" ) return "varjú";
			if ( c == "npc_pigeon" ) return "galamb";
			if ( c == "npc_seagull" ) return "sirály";
		}
		if ( IsHazard( o ) && ( ContainsStr( o.modelName, "explosive" ) ||
			ContainsStr( o.modelName, "oildrum" ) ||
			ContainsStr( o.modelName, "barrel" ) ||
			c == "prop_physics_explosive" ) )
			return "robbanó hordó (mozgatható, gravitációs fegyverrel)";
		if ( c == "env_fire" ) return "tűz";
		if ( c == "prop_combine_ball" ) return "energia-gömb (gravitációs fegyverrel megfogható)";
		if ( c == "npc_mine" ) return "hopper akna";
		if ( c == "func_tracktrain" ) return "vonat";
		if ( IsVendingMachine( o ) ) return "üdítőautomata";
		if ( c == "prop_door_rotating" || c == "func_door_rotating" )
			return "ajtó";
		if ( c == "func_door" ) return "tolóajtó";
		if ( StartsWithStr( c, "func_door" ) ) return "ajtó";
		if ( StartsWithStr( c, "prop_door" ) ) return "ajtó";
		if ( StartsWithStr( c, "func_button" ) ||
			StartsWithStr( c, "func_rot_button" ) ) return "kapcsoló";
		if ( c == "item_healthcharger" || c == "func_healthcharger" )
			return "életerő-töltőállomás";
		if ( c == "item_suitcharger" || c == "func_recharge" )
			return "ruhaenergia-töltőállomás";
		if ( c == "item_ammo_crate" ) return "lőszeres láda";
		if ( c == "func_useableladder" || c == "func_ladder" )
			return "létra";
		if ( c == "prop_vehicle_jeep" ) return "buggy (jármű)";
		if ( c == "prop_vehicle_airboat" ) return "légpárnás hajó";
		if ( c == "item_healthkit" ) return "elsősegélycsomag";
		if ( c == "item_healthvial" ) return "életerő-fiola";
		if ( c == "item_battery" ) return "ruhaenergia-cella";
		if ( c == "item_suit" || c == "item_hev" ) return "HEV ruha";
		if ( StartsWithStr( c, "item_ammo" ) || StartsWithStr( c, "ammo_" ) )
			return "lőszer";
		if ( StartsWithStr( c, "item_box" ) ) return "lőszeres doboz";
		if ( c == "weapon_crowbar" ) return "feszítővas";
		if ( c == "weapon_physcannon" ) return "gravitációs fegyver";
		if ( c == "weapon_pistol" ) return "pisztoly";
		if ( c == "weapon_357" ) return "magnum";
		if ( c == "weapon_smg1" ) return "géppisztoly";
		if ( c == "weapon_ar2" ) return "impulzusfegyver";
		if ( c == "weapon_shotgun" ) return "sörétes puska";
		if ( c == "weapon_crossbow" ) return "számszeríj";
		if ( c == "weapon_frag" ) return "gránát";
		if ( c == "weapon_rpg" ) return "rakétavető";
		if ( c == "weapon_bugbait" ) return "feromoncsali";
		if ( c == "weapon_stunstick" ) return "sokkolóbot";
		if ( c == "weapon_alyxgun" ) return "Alyx pisztolya";
		if ( StartsWithStr( c, "weapon_" ) ) return "fegyver";
		if ( ContainsStr( o.modelName, "hev" ) ||
			ContainsStr( o.modelName, "suit" ) )
			return "HEV ruha";
		if ( IsObstacleClass( c ) )
		{
			std::string model = o.modelName;
			for ( size_t i = 0; i < model.size(); ++i )
				if ( model[i] >= 'A' && model[i] <= 'Z' )
					model[i] = (char)( model[i] - 'A' + 'a' );
			if ( ContainsStr( model, "fence" ) ||
				ContainsStr( model, "chainlink" ) ) return "kerítés";
			if ( ContainsStr( model, "railing" ) ||
				ContainsStr( model, "rail" ) ) return "korlát";
			if ( ContainsStr( model, "gate" ) ) return "kapu";
			if ( ContainsStr( model, "crate" ) ||
				ContainsStr( model, "box" ) )
				return IsMovableProp( c )
					? "mozgatható láda (gravitációs fegyverrel)" : "láda";
			if ( ContainsStr( model, "barrel" ) ||
				ContainsStr( model, "oildrum" ) )
				return IsMovableProp( c )
					? "mozgatható hordó (gravitációs fegyverrel)" : "hordó";
			if ( ContainsStr( model, "train" ) ) return "vonat";
			if ( ContainsStr( model, "bench" ) ) return "pad";
			if ( ContainsStr( model, "table" ) ||
				ContainsStr( model, "desk" ) ) return "asztal";
			if ( ContainsStr( model, "wall" ) ||
				ContainsStr( model, "concrete" ) ||
				ContainsStr( model, "brick" ) ) return "falrész";
			if ( c == "func_brush" || c == "func_wall" )
				return "falrész";
			if ( !IsMovableProp( c ) ) return "akadály";
		}
		if ( IsMovableProp( c ) )
		{
			if ( ContainsStr( o.modelName, "barrel" ) ||
				ContainsStr( o.modelName, "oildrum" ) )
				return "mozgatható hordó (gravitációs fegyverrel)";
			if ( ContainsStr( o.modelName, "crate" ) ||
				ContainsStr( o.modelName, "box" ) )
				return "mozgatható láda (gravitációs fegyverrel)";
			return "mozgatható tárgy (gravitációs fegyverrel)";
		}
		if ( StartsWithStr( c, "item_" ) ) return "felvehető tárgy";
		if ( StartsWithStr( c, "prop_" ) ) return "tárgy";
		// Tartalék: értelmes, azonosítható név az osztályból, hogy a
		// naplóból vissza lehessen keresni (pl. "ismeretlen: func xyz").
		std::string readable;
		for ( size_t i = 0; i < c.size(); ++i )
			readable += ( c[i] == '_' ) ? ' ' : c[i];
		return "ismeretlen (" + readable + ")";
	}

	// Irány 8 irányban (a célzással közös megfogalmazás).
	inline std::string DirectionHu( float bearingDeg )
	{
		return AccessModTarget::DirectionHu( bearingDeg );
	}

	// Óralap szerinti irány: 0 fok = 12 óra (előtted), 90 = 3 óra
	// (jobbra), 180 = 6 óra (mögötted), -90 = 9 óra (balra).
	inline int ClockHour( float bearingDeg )
	{
		float b = bearingDeg;
		while ( b < 0.0f ) b += 360.0f;
		while ( b >= 360.0f ) b -= 360.0f;
		int hour = (int)std::floor( b / 30.0f + 0.5f );
		if ( hour == 0 || hour == 12 )
			return 12;
		return hour;
	}

	// Egy objektum bemondása, pl.:
	// "zombine, 8 méter, előtted jobbra, 2 óra irányban, téged támad"
	// "elsősegélycsomag, 3 méter, balra, 9 óra irányban, fölötted 2 méterrel"
	inline std::string DescribeHu( const Object &o, bool withClock = true )
	{
		char buf[512];
		int dist = (int)std::floor( o.distanceMeters + 0.5f );
		if ( dist < 1 ) dist = 1;
		if ( withClock )
			snprintf( buf, sizeof( buf ), "%s, %d méter, %s, %d óra irányban",
				NameHu( o ).c_str(), dist,
				DirectionHu( o.bearingDeg ).c_str(), ClockHour( o.bearingDeg ) );
		else
			snprintf( buf, sizeof( buf ), "%s, %d méter, %s",
				NameHu( o ).c_str(), dist,
				DirectionHu( o.bearingDeg ).c_str() );
		std::string out = buf;
		// Magasságkülönbség csak jelentős eltérésnél (lépcső, erkély).
		if ( std::fabs( o.heightDiffMeters ) >= 1.5f )
		{
			int h = (int)std::floor( std::fabs( o.heightDiffMeters ) + 0.5f );
			snprintf( buf, sizeof( buf ), ", %s %d méterrel",
				o.heightDiffMeters > 0.0f ? "fölötted" : "alattad", h );
			out += buf;
		}
		if ( o.attacking )
			out += ", téged támad";
		if ( o.missionObjective && Categorize( o ) != CAT_OBJECTIVE )
			out += ", küldetéscél";
		if ( !o.visible )
			out += ", fal mögött lehet";
		return out;
	}

	// Rendezési pont: kategóriaprioritás, támadó ellenség előrébb,
	// közelebbi előrébb. Kisebb pont = fontosabb.
	inline float SortScore( const Object &o )
	{
		float score = (float)Categorize( o ) * 1000.0f + o.distanceMeters * 4.0f;
		if ( o.attacking )
			score -= 500.0f;
		if ( !o.visible )
			score += 60.0f;
		return score;
	}

	inline std::vector<Object> Sorted( std::vector<Object> objects,
		int filter, float maxDistanceMeters )
	{
		std::vector<Object> out;
		for ( size_t i = 0; i < objects.size(); ++i )
		{
			if ( !IsInteresting( objects[i] ) )
				continue;
			if ( maxDistanceMeters > 0.0f &&
				objects[i].distanceMeters > maxDistanceMeters )
				continue;
			if ( filter != FILTER_ALL && Categorize( objects[i] ) != filter )
				continue;
			out.push_back( objects[i] );
		}
		std::sort( out.begin(), out.end(),
			[]( const Object &a, const Object &b ) {
				return SortScore( a ) < SortScore( b );
			} );
		return out;
	}

	// Küldetéscél egyezése szkennerobjektummal. Az aliasok
	// (vending_machine, crate, ladder, door) modellnév alapján is
	// egyeznek, hogy az üdítőautomata küldetéscélként jelenjen meg
	// akkor is, ha az osztálya prop_physics vagy ajtóosztály.
	inline bool MatchesMissionTarget( const Object &o,
		const std::string &targetClass, const std::string &targetName )
	{
		if ( !targetName.empty() && targetName != "-" &&
			LowerStr( o.entityName ) == LowerStr( targetName ) )
			return true;
		if ( targetClass.empty() || targetClass == "-" )
			return false;
		if ( LowerStr( o.className ) == LowerStr( targetClass ) )
			return true;
		if ( targetClass == "vending_machine" ||
			targetClass == "uditoautomata" )
			return IsVendingMachine( o );
		if ( targetClass == "crate" || targetClass == "box" )
		{
			std::string model = LowerStr( o.modelName );
			return IsMovableProp( o.className ) &&
				( ContainsStr( model, "crate" ) ||
				  ContainsStr( model, "box" ) );
		}
		if ( targetClass == "ladder" )
			return o.className == "func_useableladder" ||
				o.className == "func_ladder";
		if ( targetClass == "door" )
			return IsDoorClass( o.className );
		if ( targetClass == "item_suit" )
			return o.className == "item_suit" ||
				o.className == "item_hev" ||
				ContainsStr( LowerStr( o.modelName ), "hev" );
		return false;
	}

	// Szkenner-állapotgép: pillanatkép, szűrő, körbejárás, áttekintés,
	// ismétlésvédelem. A kliens minden szerver-pillanatképnél
	// Update()-et hív; a V áttekintést, a Shift+V léptetést kér.
	class Scanner
	{
	public:
		Scanner()
			: m_filter( FILTER_ALL ), m_currentId( -1 ),
			  m_maxDistance( 40.0f ), m_withClock( true ),
			  m_lastOverviewTime( -1000.0 ) {}

		void Configure( float maxDistanceMeters, bool withClock )
		{
			if ( maxDistanceMeters > 0.0f )
				m_maxDistance = maxDistanceMeters;
			m_withClock = withClock;
		}

		int Filter() const { return m_filter; }
		const std::vector<Object> &Ordered() const { return m_ordered; }
		int CurrentId() const { return m_currentId; }

		const Object *Current() const
		{
			for ( size_t i = 0; i < m_ordered.size(); ++i )
				if ( m_ordered[i].id == m_currentId )
					return &m_ordered[i];
			return NULL;
		}

		void Update( const std::vector<Object> &snapshot )
		{
			m_snapshot = snapshot;
			Rebuild();
		}

		// Kategóriaszűrő váltása körbe: minden -> küldetéscél ->
		// veszélyek -> ... -> felvehető -> minden. Bemondandó szöveg.
		std::string CycleFilter()
		{
			// CAT_UNKNOWN nem önálló szűrő: csak "minden" alatt látszik.
			if ( m_filter == FILTER_ALL )
				m_filter = CAT_OBJECTIVE;
			else if ( m_filter >= CAT_OBSTACLE )
				m_filter = FILTER_ALL;
			else
				++m_filter;
			m_currentId = -1;
			Rebuild();
			char buf[256];
			snprintf( buf, sizeof( buf ),
				"Szkenner szűrő: %s. %d objektum a hatótávolságban.",
				FilterNameHu( m_filter ), (int)m_ordered.size() );
			return buf;
		}

		void SetFilter( int filter )
		{
			m_filter = filter;
			m_currentId = -1;
			Rebuild();
		}

		// Környezet áttekintése: kategóriánként a legfontosabb (legközelebbi,
		// támadó esetén az) objektum, darabszámmal. Ismétlésvédelem:
		// ugyanaz az áttekintés rövid időn belül nem mondódik be újra,
		// kivéve ha force igaz (a felhasználó kifejezetten kérte).
		std::string OverviewHu( double now, bool force,
			const std::string &emptyReasonHu = "" )
		{
			std::string text = BuildOverview();
			if ( m_ordered.empty() && !emptyReasonHu.empty() )
				text += " " + emptyReasonHu;
			if ( !force && text == m_lastOverview &&
				now - m_lastOverviewTime < 3.0 )
				return "";
			m_lastOverview = text;
			m_lastOverviewTime = now;
			return text;
		}

		// Következő (+1) vagy előző (-1) objektum körbejárása a
		// szűrt listában. Bemondandó szöveg.
		std::string Cycle( int direction )
		{
			if ( m_ordered.empty() )
			{
				m_currentId = -1;
				if ( m_filter == FILTER_ALL )
					return "A közelben nincs bemondható objektum.";
				return std::string( "Ebben a kategóriában nincs objektum a közelben: " ) +
					FilterNameHu( m_filter ) + ".";
			}
			int idx = -1;
			for ( size_t i = 0; i < m_ordered.size(); ++i )
				if ( m_ordered[i].id == m_currentId )
					idx = (int)i;
			if ( idx < 0 )
				idx = direction >= 0 ? 0 : (int)m_ordered.size() - 1;
			else
			{
				idx += direction >= 0 ? 1 : -1;
				if ( idx >= (int)m_ordered.size() ) idx = 0;
				if ( idx < 0 ) idx = (int)m_ordered.size() - 1;
			}
			const Object &o = m_ordered[(size_t)idx];
			m_currentId = o.id;
			char buf[768];
			snprintf( buf, sizeof( buf ),
				"%s. (%d/%d, %s) Kiválasztva: G odavezet hozzá, "
				"B akciót hajt végre rajta.",
				DescribeHu( o, m_withClock ).c_str(), idx + 1,
				(int)m_ordered.size(),
				CategoryNameHu( Categorize( o ) ) );
			return buf;
		}

		void Reset()
		{
			m_filter = FILTER_ALL;
			m_snapshot.clear();
			m_ordered.clear();
			m_currentId = -1;
			m_lastOverview.clear();
			m_lastOverviewTime = -1000.0;
		}

	private:
		void Rebuild()
		{
			m_ordered = Sorted( m_snapshot, m_filter, m_maxDistance );
			if ( m_currentId >= 0 && !Current() )
				m_currentId = -1;
		}

		std::string BuildOverview() const
		{
			// Áttekintés mindig az összes kategóriából, szűrőtől
			// függetlenül: ez a "mi van körülöttem" gyors válasz.
			// Sorrend: küldetéscél, EMBEREK (kiemelt: civilek,
			// rendőrök, Alyx, Barney, Kleiner névvel, iránnyal,
			// távolsággal, legfeljebb négyen), ellenségek, veszélyek,
			// ajtók, használható, felvehető, akadályok.
			std::vector<Object> all = Sorted( m_snapshot, FILTER_ALL,
				m_maxDistance );
			if ( all.empty() )
				return "Környezet: a közelben nincs bemondható objektum.";
			std::string out = "Környezet:";
			// Küldetéscél elöl, ha van.
			for ( size_t i = 0; i < all.size(); ++i )
			{
				if ( Categorize( all[i] ) != CAT_OBJECTIVE )
					continue;
				out += " Küldetéscél: " + DescribeHu( all[i], m_withClock ) + ".";
				break;
			}
			// Emberek: társak és emberi ellenségek (rendőr, katona)
			// együtt, távolság szerint, névvel.
			{
				std::vector<const Object *> people;
				for ( size_t i = 0; i < all.size(); ++i )
					if ( IsPersonClass( all[i].className ) ||
						Categorize( all[i] ) == CAT_ALLY )
						people.push_back( &all[i] );
				std::sort( people.begin(), people.end(),
						[]( const Object *a, const Object *b ) {
							return a->distanceMeters < b->distanceMeters;
						} );
				if ( !people.empty() )
				{
					char buf[256];
					snprintf( buf, sizeof( buf ), " Emberek: %d.",
						(int)people.size() );
					out += buf;
					for ( size_t i = 0; i < people.size() && i < 4; ++i )
						out += " " + DescribeHu( *people[i], m_withClock ) + ".";
					if ( people.size() > 4 )
					{
						snprintf( buf, sizeof( buf ),
							" És még %d ember a közelben.",
							(int)people.size() - 4 );
						out += buf;
					}
				}
			}
			static const int kOrder[] = { CAT_ENEMY, CAT_HAZARD, CAT_DOOR,
				CAT_USABLE, CAT_PICKUP, CAT_OBSTACLE };
			for ( size_t k = 0; k < sizeof( kOrder ) / sizeof( kOrder[0] ); ++k )
			{
				int cat = kOrder[k];
				const Object *best = NULL;
				int count = 0;
				for ( size_t i = 0; i < all.size(); ++i )
				{
					if ( Categorize( all[i] ) != cat )
						continue;
					// Emberek már szerepeltek a kiemelt csoportban.
					if ( cat == CAT_ENEMY && IsPersonClass( all[i].className ) )
						continue;
					++count;
					if ( !best )
						best = &all[i];
				}
				if ( !best )
					continue;
				char buf[768];
				if ( count > 1 )
					snprintf( buf, sizeof( buf ), " %s: %d, legközelebbi: %s.",
						CategoryNameHu( cat ), count,
						DescribeHu( *best, m_withClock ).c_str() );
				else
					snprintf( buf, sizeof( buf ), " %s: %s.",
						CategoryNameHu( cat ),
						DescribeHu( *best, m_withClock ).c_str() );
				out += buf;
			}
			if ( out == "Környezet:" )
				out = "Környezet: a közelben nincs bemondható objektum.";
			return out;
		}

		std::vector<Object> m_snapshot;
		std::vector<Object> m_ordered;
		int m_filter;
		int m_currentId;
		float m_maxDistance;
		bool m_withClock;
		std::string m_lastOverview;
		double m_lastOverviewTime;
	};
}
