// Küldetéscél-feloldás motorfüggetlen logikája (0.9.1).
//
// A 0.9.0 visszajelzése: „Nem találja az objektumokat, ahová oda kell
// vezetni.” Az audit három okot talált:
//  1. A target_name sosem jutott el a szerverhez (csak target_class).
//  2. A célkeresés a szkenner pillanatképére támaszkodott (80 m és
//     48 objektum korlát), így a távoli/zsúfolt cél kieshetett.
//  3. A tartalék a legközelebbi ajtót választotta irány nélkül, ami
//     gyakran a játékos mögötti, már elhagyott ajtó volt.
//
// Itt a feloldás teljes pályás jelöltlistán, távolságkorlát nélkül fut,
// rétegekben: pontos név -> név-minta (* joker) -> pontos osztály ->
// osztály-minta/alias -> akció szerinti kategória -> pályakijárat /
// landmark / előrefelé eső ajtó. Minden jelölt pontszámot kap
// (távolság + mögöttes irány büntetése), a diagnosztika a legjobb
// jelölteket is visszaadja bemondáshoz és naplózáshoz.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "scanner.h"

namespace AccessModGoal
{
	struct Candidate
	{
		int id;
		std::string className;
		std::string entityName;
		std::string modelName;
		float pos[3];
		float distanceMeters;
		float bearingDeg; // 0 = előtted, +-180 = mögötted
		int health;
		bool owned;       // kézben lévő tárgy/fegyver
		Candidate() : id( -1 ), distanceMeters( 0.0f ), bearingDeg( 0.0f ),
			health( 0 ), owned( false )
		{
			pos[0] = pos[1] = pos[2] = 0.0f;
		}
	};

	struct Query
	{
		std::string targetClass; // pl. npc_alyx, prop_physics*, -
		std::string targetName;  // entitásnév vagy minta * jokerrel, -
		std::string action;      // goto/follow/use/puzzle/climb/combat/wait
		std::string stepId;
	};

	struct Result
	{
		bool found;
		Candidate best;
		int tier;              // melyik réteg találta meg (0..7)
		std::string reasonHu;  // bemondható indoklás
		std::vector<Candidate> nearest; // legközelebbi releváns jelöltek
		Result() : found( false ), tier( -1 ) {}
	};

	inline std::string Lower( std::string s )
	{
		for ( size_t i = 0; i < s.size(); ++i )
			s[i] = (char)tolower( (unsigned char)s[i] );
		return s;
	}

	// Egyszerű joker-egyezés: * = tetszőleges rész, ? = egy karakter.
	// Kis/nagybetű nem számít (a pályaentitás-nevek vegyesek lehetnek).
	inline bool WildcardMatch( const std::string &patternRaw,
		const std::string &valueRaw )
	{
		std::string p = Lower( patternRaw );
		std::string v = Lower( valueRaw );
		size_t pi = 0, vi = 0, starP = std::string::npos, starV = 0;
		while ( vi < v.size() )
		{
			if ( pi < p.size() && ( p[pi] == '?' || p[pi] == v[vi] ) )
			{
				++pi; ++vi;
			}
			else if ( pi < p.size() && p[pi] == '*' )
			{
				starP = pi++;
				starV = vi;
			}
			else if ( starP != std::string::npos )
			{
				pi = starP + 1;
				vi = ++starV;
			}
			else
				return false;
		}
		while ( pi < p.size() && p[pi] == '*' )
			++pi;
		return pi == p.size();
	}

	inline bool HasWildcard( const std::string &s )
	{
		return s.find( '*' ) != std::string::npos ||
			s.find( '?' ) != std::string::npos;
	}

	inline bool IsEmptyTarget( const std::string &s )
	{
		return s.empty() || s == "-";
	}

	// Osztály-aliasok: a küldetésfájl emberi nevei és a motor
	// osztályai közötti megfeleltetés, plusz gyakori változatok.
	inline std::vector<std::string> ClassAliases( const std::string &cls )
	{
		std::vector<std::string> out;
		out.push_back( cls );
		if ( cls == "npc_citizen" || cls == "citizen" )
		{
			out.push_back( "npc_citizen" );
			out.push_back( "npc_refugee" );
		}
		else if ( cls == "crate" || cls == "box" || cls == "lada" )
		{
			// prop_physics önmagában nem elég (hordó is az lehet):
			// a modellnév dönt a ClassMatches végén.
			out.push_back( "item_ammo_crate" );
		}
		else if ( cls == "ladder" || cls == "letra" )
		{
			out.push_back( "func_useableladder" );
			out.push_back( "func_ladder" );
		}
		else if ( cls == "door" || cls == "ajto" )
		{
			out.push_back( "prop_door_rotating" );
			out.push_back( "func_door" );
			out.push_back( "func_door_rotating" );
		}
		else if ( cls == "button" || cls == "kapcsolo" || cls == "lever" )
		{
			out.push_back( "func_button" );
			out.push_back( "func_rot_button" );
		}
		else if ( cls == "exit" || cls == "kijarat" )
		{
			out.push_back( "trigger_changelevel" );
			out.push_back( "info_landmark" );
		}
		else if ( cls == "vending_machine" || cls == "uditoautomata" ||
			cls == "soda_machine" )
		{
			// Osztály önmagában nem elég: a modell/entitásnév dönt a
			// ClassMatches végén (prop_physics és ajtóváltozat is lehet).
			out.push_back( "vending_machine" );
		}
		else if ( cls == "item_suit" )
			out.push_back( "item_suit" );
		else if ( cls == "weapon_physcannon" )
		{
			out.push_back( "weapon_physcannon" );
			out.push_back( "weapon_physgun" );
		}
		else if ( cls == "energy_orb" || cls == "energia_gomb" )
			out.push_back( "prop_combine_ball" );
		else if ( cls == "charger" || cls == "toltoallomas" )
		{
			out.push_back( "item_healthcharger" );
			out.push_back( "func_healthcharger" );
			out.push_back( "item_suitcharger" );
			out.push_back( "func_recharge" );
		}
		else if ( cls == "health_charger" )
		{
			out.push_back( "item_healthcharger" );
			out.push_back( "func_healthcharger" );
		}
		else if ( cls == "suit_charger" )
		{
			out.push_back( "item_suitcharger" );
			out.push_back( "func_recharge" );
		}
		else if ( cls == "vehicle" || cls == "van" || cls == "train" ||
			cls == "jarmu" || cls == "vonat" )
		{
			out.push_back( "prop_vehicle_jeep" );
			out.push_back( "func_tracktrain" );
			out.push_back( "prop_physics" );
		}
		else if ( cls == "panel" || cls == "console" || cls == "konzol" )
		{
			out.push_back( "func_button" );
			out.push_back( "func_rot_button" );
			out.push_back( "prop_physics" );
		}
		else if ( cls == "movable" || cls == "mozgathato" )
			out.push_back( "prop_physics*" );
		return out;
	}

	inline bool ClassMatches( const std::string &queryClass,
		const Candidate &c )
	{
		if ( IsEmptyTarget( queryClass ) )
			return false;
		std::vector<std::string> aliases = ClassAliases( queryClass );
		for ( size_t i = 0; i < aliases.size(); ++i )
		{
			if ( HasWildcard( aliases[i] ) )
			{
				if ( WildcardMatch( aliases[i], c.className ) )
					return true;
			}
			else if ( Lower( aliases[i] ) == Lower( c.className ) )
				return true;
		}
		// Üdítőautomata keresésnél a modell/entitásnév dönt.
		if ( queryClass == "vending_machine" ||
			queryClass == "uditoautomata" || queryClass == "soda_machine" )
		{
			AccessModScan::Object o;
			o.className = c.className;
			o.entityName = c.entityName;
			o.modelName = c.modelName;
			return AccessModScan::IsVendingMachine( o );
		}
		// Láda keresésnél a modell dönt: prop_physics, de crate/box modell.
		if ( queryClass == "crate" || queryClass == "box" )
		{
			std::string model = Lower( c.modelName );
			return AccessModScan::IsMovableProp( c.className ) &&
				( model.find( "crate" ) != std::string::npos ||
				  model.find( "box" ) != std::string::npos );
		}
		return false;
	}

	// Történeti társak: szkriptelt állapotban az életerő 0 lehet
	// (pl. Alyx a laborban), mégis ők a cél. A naplóban Alyx
	// helyett Dr. Kleiner lett a cél, mert az npc_alyx jelölt
	// életerő-szűrésen kiesett, és a "legközelebbi társ" réteg
	// lépett életbe.
	inline bool IsStoryAllyClass( const std::string &cls )
	{
		return cls == "npc_alyx" || cls == "npc_barney" ||
			cls == "npc_kleiner" || cls == "npc_eli" ||
			cls == "npc_mossman" || cls == "npc_dog" ||
			cls == "npc_gman" || cls == "npc_breen" ||
			cls == "npc_magnusson";
	}

	inline bool IsUsableCandidate( const Candidate &c )
	{
		if ( c.className.empty() || c.className == "player" ||
			c.className == "worldspawn" )
			return false;
		if ( c.owned )
			return false;
		if ( AccessModScan::StartsWithStr( c.className, "npc_" ) &&
			c.health <= 0 && !IsStoryAllyClass( c.className ) )
			return false;
		return true;
	}

	// Pontszám: kisebb = jobb. A mögöttes jelölt büntetést kap, hogy a
	// tartalék ne a már elhagyott ajtóhoz/kijárathoz vezessen vissza.
	inline float Score( const Candidate &c, bool preferForward )
	{
		float score = c.distanceMeters;
		if ( preferForward )
		{
			float b = std::fabs( c.bearingDeg );
			if ( b > 120.0f )
				score += 25.0f;      // egyértelműen mögötted
			else if ( b > 75.0f )
				score += 8.0f;       // oldalra esik
		}
		return score;
	}

	inline const Candidate *BestOf( const std::vector<Candidate> &all,
		bool ( *pred )( const Candidate &, const Query & ),
		const Query &q, bool preferForward )
	{
		const Candidate *best = NULL;
		float bestScore = 0.0f;
		for ( size_t i = 0; i < all.size(); ++i )
		{
			if ( !IsUsableCandidate( all[i] ) || !pred( all[i], q ) )
				continue;
			float s = Score( all[i], preferForward );
			if ( !best || s < bestScore )
			{
				best = &all[i];
				bestScore = s;
			}
		}
		return best;
	}

	inline bool PredExactName( const Candidate &c, const Query &q )
	{
		return !IsEmptyTarget( q.targetName ) && !HasWildcard( q.targetName ) &&
			Lower( c.entityName ) == Lower( q.targetName );
	}
	inline bool PredNamePattern( const Candidate &c, const Query &q )
	{
		return !IsEmptyTarget( q.targetName ) &&
			WildcardMatch( q.targetName, c.entityName );
	}
	inline bool PredClass( const Candidate &c, const Query &q )
	{
		return ClassMatches( q.targetClass, c );
	}
	inline bool PredExit( const Candidate &c, const Query & )
	{
		return c.className == "trigger_changelevel";
	}
	inline bool PredLandmark( const Candidate &c, const Query & )
	{
		return c.className == "info_landmark" ||
			c.className == "info_target" ||
			c.className == "path_track";
	}
	inline bool PredDoor( const Candidate &c, const Query & )
	{
		return AccessModScan::IsDoorClass( c.className );
	}
	inline bool PredLadder( const Candidate &c, const Query & )
	{
		return c.className == "func_useableladder" ||
			c.className == "func_ladder";
	}
	inline bool PredCrate( const Candidate &c, const Query & )
	{
		Query q; q.targetClass = "crate";
		return ClassMatches( "crate", c );
	}
	inline bool PredUsable( const Candidate &c, const Query & )
	{
		AccessModScan::Object o;
		o.className = c.className;
		o.entityName = c.entityName;
		o.modelName = c.modelName;
		return AccessModScan::IsVendingMachine( o ) ||
			AccessModScan::IsUsableClass( c.className ) ||
			AccessModScan::IsDoorClass( c.className );
	}
	inline bool PredPickup( const Candidate &c, const Query & )
	{
		return AccessModScan::IsPickupClass( c.className );
	}
	inline bool PredAlly( const Candidate &c, const Query & )
	{
		AccessModScan::Object o;
		o.className = c.className;
		o.health = c.health;
		if ( c.className == "npc_pigeon" || c.className == "npc_crow" ||
			c.className == "npc_seagull" )
			return false; // madár nem társ-cél (log: Alyx helyett galamb)
		return AccessModScan::StartsWithStr( c.className, "npc_" ) &&
			AccessModScan::Categorize( o ) == AccessModScan::CAT_ALLY;
	}
	inline bool PredMovable( const Candidate &c, const Query & )
	{
		return AccessModScan::IsMovableProp( c.className );
	}
	inline bool PredInteresting( const Candidate &c, const Query & )
	{
		AccessModScan::Object o;
		o.className = c.className;
		o.modelName = c.modelName;
		o.health = c.health;
		return AccessModScan::IsInteresting( o ) ||
			c.className == "trigger_changelevel" ||
			c.className == "info_landmark";
	}

	inline std::string NameHu( const Candidate &c )
	{
		if ( c.className == "trigger_changelevel" )
			return "a pálya kijárata";
		if ( c.className == "info_landmark" ||
			c.className == "info_target" || c.className == "path_track" )
			return "a következő szakasz pontja";
		AccessModScan::Object o;
		o.className = c.className;
		o.entityName = c.entityName;
		o.modelName = c.modelName;
		o.health = c.health;
		return AccessModScan::NameHu( o );
	}

	inline std::string DescribeHu( const Candidate &c )
	{
		char buf[512];
		int dist = (int)std::floor( c.distanceMeters + 0.5f );
		if ( dist < 1 ) dist = 1;
		snprintf( buf, sizeof( buf ), "%s, %d méter, %s",
			NameHu( c ).c_str(), dist,
			AccessModScan::DirectionHu( c.bearingDeg ).c_str() );
		return buf;
	}

	// Teljes feloldás rétegekben. preferForward: tartalék rétegeknél
	// az előrefelé eső jelöltet részesítjük előnyben.
	inline Result Resolve( const std::vector<Candidate> &all,
		const Query &q )
	{
		Result r;
		struct Tier
		{
			bool ( *pred )( const Candidate &, const Query & );
			bool forward;
			const char *reason;
		};
		std::vector<Tier> tiers;
		// 0-2: kifejezett cél (név, név-minta, osztály/alias).
		tiers.push_back( Tier{ &PredExactName, false,
			"a küldetéscél neve alapján" } );
		tiers.push_back( Tier{ &PredNamePattern, false,
			"a küldetéscél név-mintája alapján" } );
		// Goto/use/puzzle lépésnél az előtted lévő azonos típusú cél
		// a valószínű (pl. utasok a vonaton), követésnél bármely irány.
		tiers.push_back( Tier{ &PredClass, q.action != "follow",
			"a küldetéscél típusa alapján" } );
		// 3: akció szerinti kategória.
		if ( q.action == "puzzle" || q.action == "climb" )
		{
			tiers.push_back( Tier{ &PredLadder, true,
				"a fejtörőhöz tartozó létra" } );
			tiers.push_back( Tier{ &PredCrate, true,
				"a fejtörőhöz tartozó láda" } );
			tiers.push_back( Tier{ &PredMovable, true,
				"mozgatható tárgy a fejtörőhöz" } );
		}
		else if ( q.action == "use" )
		{
			tiers.push_back( Tier{ &PredUsable, true,
				"használható tárgy vagy ajtó" } );
			tiers.push_back( Tier{ &PredPickup, true,
				"felvehető tárgy" } );
		}
		else if ( q.action == "follow" )
		{
			tiers.push_back( Tier{ &PredAlly, false,
				"a keresett társ nem található, helyette a legközelebbi társ" } );
		}
		// 4-6: pályakijárat, landmark, előrefelé eső ajtó.
		tiers.push_back( Tier{ &PredExit, true, "a pálya kijárata" } );
		tiers.push_back( Tier{ &PredLandmark, true,
			"a következő szakasz pontja" } );
		tiers.push_back( Tier{ &PredDoor, true,
			"az előtted lévő legközelebbi ajtó" } );
		tiers.push_back( Tier{ &PredInteresting, true,
			"a legközelebbi releváns objektum" } );

		for ( size_t t = 0; t < tiers.size(); ++t )
		{
			const Candidate *best = BestOf( all, tiers[t].pred, q,
				tiers[t].forward );
			if ( best )
			{
				r.found = true;
				r.best = *best;
				r.tier = (int)t;
				r.reasonHu = tiers[t].reason;
				break;
			}
		}
		// Diagnosztika: legközelebbi releváns jelöltek (max 5).
		std::vector<Candidate> rel;
		for ( size_t i = 0; i < all.size(); ++i )
			if ( IsUsableCandidate( all[i] ) &&
				PredInteresting( all[i], q ) )
				rel.push_back( all[i] );
		std::sort( rel.begin(), rel.end(),
			[]( const Candidate &a, const Candidate &b ) {
				return a.distanceMeters < b.distanceMeters;
			} );
		if ( rel.size() > 5 )
			rel.resize( 5 );
		r.nearest = rel;
		if ( !r.found )
		{
			r.reasonHu = "nem találtam küldetéscélt, kijáratot, ajtót "
				"vagy releváns objektumot ezen a pályán";
		}
		return r;
	}

	inline std::string NearestSummaryHu( const Result &r )
	{
		if ( r.nearest.empty() )
			return "A közelben nincs bemondható objektum.";
		std::string out = "Legközelebbi jelöltek:";
		for ( size_t i = 0; i < r.nearest.size(); ++i )
			out += " " + DescribeHu( r.nearest[i] ) + ";";
		out[out.size() - 1] = '.';
		return out;
	}
}
