// Célpont-rögzítés és célzássegítés motorfüggetlen logikája.
//
// A felhasználó billentyűparanccsal (alapból T) rögzíthet célpontot:
// ismételt nyomásra a következő, Shift+T-re az előző célpont jön,
// külön paranccsal (alapból U) elengedhető. Minden lépés bemondva
// magyarul: név/típus, távolság, irány, életerő.
//
// Célzási módok (accessmod_combat_assist):
//   0 = csak bemondás (a nézés nem fordul a célpontra)
//   1 = célzás rásegítés (a nézés a célpont felé fordul, a játékos lő)
//   2 = teljes automatikus célzás (a nézés a célponton marad)
//   3 = teljes automatikus célzás + automatikus tűzharc, de a tüzelés
//       csak az accessmod_combat_auto_fire külön kapcsolóval együtt indul
//
// Ez a fejléc nem függ a Source motortól: a szerver küldi a jelöltek
// listáját (osztály, életerő, távolság, irány, láthatóság, viszony),
// a kliens itt választ, rendez és dönt a bemondásról/célzásról.
// Így Linuxon is tesztelhető.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace AccessModTarget
{
	struct Candidate
	{
		int id;                 // entitásindex (entindex)
		std::string className;  // pl. npc_zombine
		std::string entityName; // térképbeli név, ha van
		int health;
		int maxHealth;
		float distanceMeters;
		float bearingDeg;       // a nézési irányhoz képest: 0 = előtted,
		                        // pozitív = jobbra, -180..180
		bool visible;           // rálátás (szerveroldali FVisible/raycast)
		bool hostile;           // ellenséges viszony a játékoshoz
		bool friendly;          // barát (Alyx, Barney, civilek): soha nem célpont
		bool attacking;         // jelenleg a játékost támadja (GetEnemy)
		bool missionObjective;  // az aktuális küldetéslépés célja
		float pos[3];           // célpont pozíciója (testközép), célzáshoz

		Candidate()
			: id( -1 ), health( 0 ), maxHealth( 0 ), distanceMeters( 0.0f ),
			  bearingDeg( 0.0f ), visible( false ), hostile( false ),
			  friendly( false ), attacking( false ), missionObjective( false )
		{
			pos[0] = pos[1] = pos[2] = 0.0f;
		}
		bool Alive() const { return health > 0; }
	};

	// Ismert barát osztályok: akkor sem kerülnek célpontlistába, ha a
	// szerver viszonyadata hiányos lenne.
	inline bool IsFriendlyClass( const std::string &c )
	{
		return c == "npc_alyx" || c == "npc_barney" || c == "npc_citizen" ||
			c == "npc_vortigaunt" || c == "npc_dog" || c == "npc_kleiner" ||
			c == "npc_eli" || c == "npc_mossman" || c == "npc_breen" ||
			c == "npc_monk" || c == "npc_gman" || c == "npc_fisherman" ||
			c == "npc_magnusson" || c == "npc_odessa";
	}

	// Ismert ellenséges osztályok (tartalék, ha a viszonyadat semleges).
	// Az antlion szándékosan nincs itt: az Episode Two-ban barát is lehet,
	// ott a szerveroldali viszony dönt.
	inline bool IsHostileClass( const std::string &c )
	{
		static const char *kHostile[] = {
			"npc_zombie", "npc_zombine", "npc_fastzombie",
			"npc_poisonzombie", "npc_headcrab", "npc_headcrab_fast",
			"npc_headcrab_black", "npc_headcrab_poison", "npc_combine_s", "npc_combine_elite",
			"npc_metropolice", "npc_cscanner", "npc_clawscanner",
			"npc_manhack", "npc_rollermine", "npc_turret_floor",
			"npc_turret_ceiling", "npc_turret_ground", "npc_sniper",
			"npc_barnacle", "npc_hunter", "npc_strider", "npc_combinegunship",
			"npc_helicopter", "npc_stalker", "npc_ichthyosaur",
		};
		for ( size_t i = 0; i < sizeof( kHostile ) / sizeof( kHostile[0] ); ++i )
			if ( c == kHostile[i] )
				return true;
		return false;
	}

	// Magyar név bemondáshoz. Ismeretlen osztálynál az osztálynevet
	// mondjuk be, hogy a naplóból azonosítható legyen.
	inline std::string NameHu( const Candidate &cand )
	{
		const std::string &c = cand.className;
		if ( c == "npc_zombie" ) return "zombi";
		if ( c == "npc_zombine" ) return "zombine";
		if ( c == "npc_fastzombie" ) return "gyors zombi";
		if ( c == "npc_poisonzombie" ) return "mérgező zombi";
		if ( c == "npc_headcrab" ) return "fejrágó";
		if ( c == "npc_headcrab_fast" ) return "gyors fejrágó";
		if ( c == "npc_headcrab_black" || c == "npc_headcrab_poison" )
			return "mérgező fejrágó";
		if ( c == "npc_combine_s" ) return "Combine katona";
		if ( c == "npc_combine_elite" ) return "elit Combine katona";
		if ( c == "npc_metropolice" ) return "Combine rendőr";
		if ( c == "npc_cscanner" ) return "felderítő drón";
		if ( c == "npc_clawscanner" ) return "karmos drón";
		if ( c == "npc_manhack" ) return "pengés drón";
		if ( c == "npc_rollermine" ) return "gördülő akna";
		if ( c == "npc_turret_floor" || c == "npc_turret_ceiling" ||
			c == "npc_turret_ground" ) return "lövegtorony";
		if ( c == "npc_sniper" ) return "mesterlövész";
		if ( c == "npc_barnacle" ) return "barnacle";
		if ( c == "npc_hunter" ) return "vadász";
		if ( c == "npc_strider" ) return "strider";
		if ( c == "npc_combinegunship" ) return "Combine harci helikopter";
		if ( c == "npc_helicopter" ) return "harci helikopter";
		if ( c == "npc_stalker" ) return "stalker";
		if ( c == "npc_antlion" ) return "antlion";
		if ( c == "npc_antlionguard" ) return "antlion őr";
		if ( c == "npc_alyx" ) return "Alyx";
		if ( c == "npc_barney" ) return "Barney";
		if ( c == "npc_citizen" ) return "civil";
		if ( c == "npc_vortigaunt" ) return "vortigaunt";
		if ( c == "npc_dog" ) return "Dog";
		return c.empty() ? std::string( "ismeretlen célpont" ) : c;
	}

	// Irány magyarul a nézési irányhoz képest.
	inline std::string DirectionHu( float bearingDeg )
	{
		float b = bearingDeg;
		while ( b > 180.0f ) b -= 360.0f;
		while ( b < -180.0f ) b += 360.0f;
		float a = std::fabs( b );
		if ( a <= 22.5f ) return "előtted";
		if ( a >= 157.5f ) return "mögötted";
		if ( b > 0.0f )
			return a <= 67.5f ? "előtted jobbra"
				: ( a <= 112.5f ? "jobbra" : "mögötted jobbra" );
		return a <= 67.5f ? "előtted balra"
			: ( a <= 112.5f ? "balra" : "mögötted balra" );
	}

	// Célpontleírás bemondáshoz, pl.:
	// "zombine, 8 méter, előtted jobbra, életerő 65"
	inline std::string DescribeHu( const Candidate &cand )
	{
		char buf[384];
		int dist = (int)std::floor( cand.distanceMeters + 0.5f );
		if ( dist < 1 ) dist = 1;
		if ( cand.maxHealth > 0 )
			snprintf( buf, sizeof( buf ), "%s, %d méter, %s, életerő %d",
				NameHu( cand ).c_str(), dist,
				DirectionHu( cand.bearingDeg ).c_str(), cand.health );
		else
			snprintf( buf, sizeof( buf ), "%s, %d méter, %s",
				NameHu( cand ).c_str(), dist,
				DirectionHu( cand.bearingDeg ).c_str() );
		std::string out = buf;
		if ( cand.attacking )
			out += ", téged támad";
		if ( cand.missionObjective )
			out += ", küldetéscél";
		return out;
	}

	// Prioritáspont: támadó ellenség elöl, utána küldetéscél, majd a
	// legközelebbi fenyegetés; a kevés életerejű célpont enyhe előnyt kap,
	// hogy a megkezdett harc befejezhető legyen.
	inline float PriorityScore( const Candidate &cand )
	{
		float score = 1000.0f - cand.distanceMeters * 8.0f;
		if ( cand.attacking ) score += 350.0f;
		if ( cand.missionObjective ) score += 180.0f;
		if ( cand.maxHealth > 0 && cand.health > 0 )
			score += ( 1.0f - (float)cand.health / (float)cand.maxHealth ) * 40.0f;
		return score;
	}

	inline bool Eligible( const Candidate &cand )
	{
		if ( cand.className == "npc_grenade_frag" ) return false; // figyelmeztetés jár, T-célpont nem
		if ( !cand.Alive() || cand.friendly || IsFriendlyClass( cand.className ) )
			return false;
		// Csak ellenség rögzíthető; küldetéscél is csak ellenségként.
		return cand.hostile || IsHostileClass( cand.className );
	}

	struct Events
	{
		bool hit;      // a rögzített célpont életereje csökkent
		bool killed;   // a rögzített célpont meghalt
		bool lost;     // a rögzített célpont eltűnt / nincs rálátás
		std::string nameHu;
		int health;
		Events() : hit( false ), killed( false ), lost( false ), health( 0 ) {}
	};

	// Célpontválasztó állapotgép. A kliens minden szerver-pillanatképnél
	// Update()-et hív; a T billentyű Cycle()-t, az elengedés Release()-t.
	class Selector
	{
	public:
		Selector() : m_currentId( -1 ), m_currentHealth( 0 ) {}

		bool HasTarget() const { return m_currentId >= 0; }
		int CurrentId() const { return m_currentId; }
		const std::vector<Candidate> &Ordered() const { return m_ordered; }

		const Candidate *Current() const
		{
			for ( size_t i = 0; i < m_ordered.size(); ++i )
				if ( m_ordered[i].id == m_currentId )
					return &m_ordered[i];
			return NULL;
		}

		// Új pillanatkép feldolgozása. A rendezett lista csak látható,
		// rögzíthető célpontokat tartalmaz; a rögzített célpont halála
		// vagy eltűnése eseményként jelentkezik (bemondáshoz).
		Events Update( const std::vector<Candidate> &snapshot )
		{
			Events ev;
			std::vector<Candidate> next;
			const Candidate *rawCurrent = NULL;
			for ( size_t i = 0; i < snapshot.size(); ++i )
			{
				if ( snapshot[i].id == m_currentId )
					rawCurrent = &snapshot[i];
				if ( Eligible( snapshot[i] ) && snapshot[i].visible )
					next.push_back( snapshot[i] );
			}
			std::sort( next.begin(), next.end(),
				[]( const Candidate &a, const Candidate &b ) {
					return PriorityScore( a ) > PriorityScore( b );
				} );

			if ( m_currentId >= 0 )
			{
				bool stillThere = false;
				for ( size_t i = 0; i < next.size(); ++i )
					if ( next[i].id == m_currentId )
					{
						stillThere = true;
						if ( next[i].health < m_currentHealth )
						{
							ev.hit = true;
							ev.nameHu = NameHu( next[i] );
							ev.health = next[i].health;
						}
						m_currentHealth = next[i].health;
					}
				if ( !stillThere )
				{
					// A pillanatképben halottként szerepel: megöltük.
					// Egyébként elveszett (eltűnt vagy nincs rálátás).
					if ( rawCurrent && !rawCurrent->Alive() )
					{
						ev.killed = true;
						ev.nameHu = NameHu( *rawCurrent );
					}
					else
					{
						ev.lost = true;
						ev.nameHu = rawCurrent ? NameHu( *rawCurrent )
							: m_currentNameHu;
					}
					m_currentId = -1;
					m_currentHealth = 0;
					m_currentNameHu.clear();
				}
			}
			m_ordered = next;
			return ev;
		}

		// Következő (+1) vagy előző (-1) célpont rögzítése, körbejárva.
		// Visszatér a bemondandó szöveggel.
		std::string Cycle( int direction )
		{
			if ( m_ordered.empty() )
			{
				m_currentId = -1;
				return "Nincs látható ellenség a közelben, nincs mit rögzíteni.";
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
			const Candidate &cand = m_ordered[(size_t)idx];
			m_currentId = cand.id;
			m_currentHealth = cand.health;
			m_currentNameHu = NameHu( cand );
			char buf[512];
			snprintf( buf, sizeof( buf ), "Célpont rögzítve: %s. (%d/%d)",
				DescribeHu( cand ).c_str(), idx + 1, (int)m_ordered.size() );
			return buf;
		}

		std::string Release()
		{
			if ( m_currentId < 0 )
				return "Nincs rögzített célpont.";
			std::string name = m_currentNameHu;
			m_currentId = -1;
			m_currentHealth = 0;
			m_currentNameHu.clear();
			return "Célpont elengedve: " + name + ".";
		}

		void Reset()
		{
			m_ordered.clear();
			m_currentId = -1;
			m_currentHealth = 0;
			m_currentNameHu.clear();
		}

	private:
		std::vector<Candidate> m_ordered;
		int m_currentId;
		int m_currentHealth;
		std::string m_currentNameHu;
	};

	// Célzási döntés egy képkockára.
	struct AimDecision
	{
		float turnStrength; // 0 = nem fordul, 0..1 = rásegítés, 1 = rááll
		bool fire;          // automatikus tüzelés engedélyezett most
		bool reloadNeeded;  // tár üres, újratöltés kell
		AimDecision() : turnStrength( 0.0f ), fire( false ), reloadNeeded( false ) {}
	};

	// mode: accessmod_combat_assist (0 csak bemondás, 1 rásegítés,
	// 2 teljes automatikus célzás, 3 automatikus tűzharc).
	// autoFire: accessmod_combat_auto_fire külön kapcsoló; tüzelés csak
	// 2-es vagy 3-as módban, látható célpontra, kis szöghibával indul.
	inline AimDecision DecideAim( int mode, bool autoFire, bool hasTarget,
		bool visible, float angleErrorDeg, int clip, bool reloading )
	{
		AimDecision d;
		if ( !hasTarget || !visible )
			return d;
		if ( mode == 1 )
			d.turnStrength = 0.35f;
		else if ( mode >= 2 )
			d.turnStrength = 1.0f;
		d.reloadNeeded = ( clip == 0 && !reloading );
		bool fireMode = ( mode >= 3 ) || ( mode >= 2 && autoFire );
		d.fire = fireMode && autoFire && clip > 0 && !reloading &&
			std::fabs( angleErrorDeg ) <= 5.0f;
		return d;
	}

	inline std::string ModeNameHu( int mode )
	{
		switch ( mode )
		{
		case 0: return "csak bemondás";
		case 1: return "célzás rásegítés";
		case 2: return "teljes automatikus célzás";
		case 3: return "automatikus tűzharc";
		default: return "ismeretlen";
		}
	}

	// Újratöltés-jelzés harc közben: üres tárnál és újratöltés
	// indulásakor egyszer szól, nem ismétel képkockánként.
	class ReloadMonitor
	{
	public:
		enum Event { EVENT_NONE = 0, EVENT_EMPTY, EVENT_RELOADING, EVENT_READY };
		ReloadMonitor() : m_wasReloading( false ), m_emptyAnnounced( false ) {}

		Event Update( bool hasTarget, int clip, bool reloading )
		{
			if ( reloading && !m_wasReloading )
			{
				m_wasReloading = true;
				m_emptyAnnounced = false;
				return hasTarget ? EVENT_RELOADING : EVENT_NONE;
			}
			if ( !reloading && m_wasReloading )
			{
				m_wasReloading = false;
				m_emptyAnnounced = false;
				return hasTarget && clip > 0 ? EVENT_READY : EVENT_NONE;
			}
			if ( hasTarget && clip == 0 && !reloading && !m_emptyAnnounced )
			{
				m_emptyAnnounced = true;
				return EVENT_EMPTY;
			}
			if ( clip > 0 )
				m_emptyAnnounced = false;
			return EVENT_NONE;
		}

		void Reset() { m_wasReloading = false; m_emptyAnnounced = false; }

	private:
		bool m_wasReloading;
		bool m_emptyAnnounced;
	};
}
