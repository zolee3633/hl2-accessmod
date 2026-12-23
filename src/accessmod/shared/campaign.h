// Kampányfelismerés és fejezetadatok az egyesített Steam-kiadáshoz.
//
// A 20. évfordulós frissítés óta egyetlen Half-Life 2 telepítés (Steam
// AppID 220) tartalmazza a Half-Life 2, az Episode One és az Episode Two
// kampányt is; a főmenüből választhatók. Az AccessMod egyetlen modként
// szolgálja ki mindhármat: a kampányt a pályanév előtagjából ismeri fel.
//
// Ez a fejléc motorfüggetlen (nincs SDK-include), így Linuxon egységtesztelhető.
#pragma once
#include <cstring>
#include <string>

namespace AccessModCampaign
{
	enum Campaign
	{
		CAMPAIGN_UNKNOWN = 0,
		CAMPAIGN_HL2,
		CAMPAIGN_EP1,
		CAMPAIGN_EP2,
	};

	struct Chapter
	{
		const char *titleHu;   // bemondott fejezetcím (magyar körülírás/eredeti cím)
		const char *startMap;  // a fejezet első pályája
	};

	inline bool StartsWith( const std::string &s, const char *prefix )
	{
		size_t n = strlen( prefix );
		return s.size() >= n && s.compare( 0, n, prefix ) == 0;
	}

	// Pályanév -> kampány. Előtagok:
	//   HL2: d1_ / d2_ / d3_ (pl. d1_trainstation_01, d2_coast_01, d3_c17_01)
	//   EP1: ep1_            (pl. ep1_citadel_00, ep1_c17_00)
	//   EP2: ep2_            (pl. ep2_outland_01)
	inline Campaign Detect( const char *pMapName )
	{
		if ( !pMapName )
			return CAMPAIGN_UNKNOWN;
		std::string map = pMapName;
		// Kiterjesztés és útvonal levágása, kisbetűsítés.
		size_t slash = map.find_last_of( "/\\" );
		if ( slash != std::string::npos )
			map = map.substr( slash + 1 );
		size_t dot = map.find( '.' );
		if ( dot != std::string::npos )
			map = map.substr( 0, dot );
		for ( size_t i = 0; i < map.size(); ++i )
			if ( map[i] >= 'A' && map[i] <= 'Z' )
				map[i] = (char)( map[i] - 'A' + 'a' );

		if ( StartsWith( map, "ep1_" ) )
			return CAMPAIGN_EP1;
		if ( StartsWith( map, "ep2_" ) )
			return CAMPAIGN_EP2;
		if ( StartsWith( map, "d1_" ) || StartsWith( map, "d2_" ) || StartsWith( map, "d3_" ) )
			return CAMPAIGN_HL2;
		return CAMPAIGN_UNKNOWN;
	}

	// Küldetésadatbázis-mappa kampányonként:
	// resource/accessmod/missions/<hl2|ep1|ep2>/<pályanév>.txt
	inline const char *Folder( Campaign c )
	{
		switch ( c )
		{
		case CAMPAIGN_HL2: return "hl2";
		case CAMPAIGN_EP1: return "ep1";
		case CAMPAIGN_EP2: return "ep2";
		default: return "";
		}
	}

	inline const char *NameHu( Campaign c )
	{
		switch ( c )
		{
		case CAMPAIGN_HL2: return "Half-Life 2";
		case CAMPAIGN_EP1: return "Half-Life 2: Episode One";
		case CAMPAIGN_EP2: return "Half-Life 2: Episode Two";
		default: return "ismeretlen kampány";
		}
	}

	inline const char *FirstMap( Campaign c )
	{
		switch ( c )
		{
		case CAMPAIGN_HL2: return "d1_trainstation_01";
		case CAMPAIGN_EP1: return "ep1_citadel_00";
		case CAMPAIGN_EP2: return "ep2_outland_01";
		default: return "";
		}
	}

	// Fejezetek kezdőpályái. A HL2 és EP1 listája közösségi pályalisták
	// alapján ellenőrzött; az EP2 kezdőpályák az első játékbeli teszt
	// során igazolandók (lásd PLAN.md, nyitott bizonytalanságok).
	inline const Chapter *Chapters( Campaign c, int &count )
	{
		static const Chapter kHl2[] = {
			{ "1. fejezet: Point Insertion", "d1_trainstation_01" },
			{ "2. fejezet: A Red Letter Day", "d1_trainstation_05" },
			{ "3. fejezet: Route Kanal", "d1_canals_01" },
			{ "4. fejezet: Water Hazard", "d1_canals_06" },
			{ "5. fejezet: Black Mesa East", "d1_eli_01" },
			{ "6. fejezet: We Don't Go To Ravenholm", "d1_town_01" },
			{ "7. fejezet: Highway 17", "d2_coast_01" },
			{ "8. fejezet: Sandtraps", "d2_coast_09" },
			{ "9. fejezet: Nova Prospekt", "d2_prison_02" },
			{ "9a. fejezet: Entanglement", "d2_prison_06" },
			{ "10. fejezet: Anticitizen One", "d3_c17_02" },
			{ "11. fejezet: Follow Freeman", "d3_c17_09" },
			{ "12. fejezet: Our Benefactors", "d3_citadel_01" },
			{ "13. fejezet: Dark Energy", "d3_breen_01" },
		};
		static const Chapter kEp1[] = {
			{ "1. fejezet: Undue Alarm", "ep1_citadel_00" },
			{ "2. fejezet: Direct Intervention", "ep1_citadel_03" },
			{ "3. fejezet: Lowlife", "ep1_c17_00" },
			{ "4. fejezet: Urban Flight", "ep1_c17_01" },
			{ "5. fejezet: Exit 17", "ep1_c17_05" },
		};
		static const Chapter kEp2[] = {
			{ "1. fejezet: To the White Forest", "ep2_outland_01" },
			{ "2. fejezet: This Vortal Coil", "ep2_outland_02" },
			{ "3. fejezet: Freeman Pontifex", "ep2_outland_05" },
			{ "4. fejezet: Riding Shotgun", "ep2_outland_06a" },
			{ "5. fejezet: Under the Radar", "ep2_outland_09" },
			{ "6. fejezet: Our Mutual Fiend", "ep2_outland_11" },
			{ "7. fejezet: T-Minus One", "ep2_outland_12" },
		};
		switch ( c )
		{
		case CAMPAIGN_HL2: count = (int)( sizeof( kHl2 ) / sizeof( kHl2[0] ) ); return kHl2;
		case CAMPAIGN_EP1: count = (int)( sizeof( kEp1 ) / sizeof( kEp1[0] ) ); return kEp1;
		case CAMPAIGN_EP2: count = (int)( sizeof( kEp2 ) / sizeof( kEp2[0] ) ); return kEp2;
		default: count = 0; return NULL;
		}
	}

	// Teszt-ugrás a következő pályára (0.9.3): egyértelműen
	// tesztfunkció, nem a normál játékmenet része. A nyitó szakasz
	// alpályái sorban, utána a fejezetkezdő pályák. Ismeretlen
	// pályáról a kampány első pályája, az utolsóról üres.
	inline std::string NextTestMap( const std::string &current )
	{
		static const char *kSeq[] = {
			"d1_trainstation_01", "d1_trainstation_02",
			"d1_trainstation_03", "d1_trainstation_04",
			"d1_trainstation_05", "d1_canals_01", "d1_canals_06",
			"d1_eli_01", "d1_town_01", "d2_coast_01",
			"d2_coast_09", "d2_prison_02", "d2_prison_06",
			"d3_c17_02", "d3_c17_09", "d3_citadel_01",
			"d3_breen_01",
			"ep1_citadel_00", "ep1_citadel_01", "ep1_citadel_02",
			"ep1_citadel_02b", "ep1_citadel_03", "ep1_citadel_04",
			"ep1_c17_00",
			"ep1_c17_01", "ep1_c17_05",
			"ep2_outland_01", "ep2_outland_02", "ep2_outland_05",
			"ep2_outland_06a", "ep2_outland_09", "ep2_outland_11",
			"ep2_outland_12"
		};
		int n = (int)( sizeof( kSeq ) / sizeof( kSeq[0] ) );
		for ( int i = 0; i < n; ++i )
			if ( current == kSeq[i] )
				return i + 1 < n ? kSeq[i + 1] : "";
		Campaign c = Detect( current.c_str() );
		return FirstMap( c );
	}
}
