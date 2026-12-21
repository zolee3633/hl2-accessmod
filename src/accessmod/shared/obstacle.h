// Akadály-bemondás motorfüggetlen logikája (0.9.2).
//
// Felhasználói visszajelzés: „Nagyon hiányosak az akadályok. Nem
// mondja be, hogy fal, láda, kerítés, mi van előttem, minek ütközök.”
//
// A szerver előrenéző trace-t futtat (középen, balra, jobbra), és az
// eltalált entitás osztályát/nevét/modelljét küldi; itt dől el a
// magyar név (fal, láda, kerítés, korlát, ajtó, NPC...), a bemondás
// szövege és a spamvédelem (ugyanaz az akadály nem ismétlődik
// folyamatosan mozgás közben).
#pragma once
#include <cmath>
#include <cstdio>
#include <string>
#include "scanner.h"

namespace AccessModObstacle
{
	struct Hit
	{
		bool hit;
		std::string className;
		std::string entityName;
		std::string modelName;
		std::string surfaceName;
		float distanceMeters;
		Hit() : hit( false ), distanceMeters( 0.0f ) {}
	};

	inline std::string LowerStr( std::string s )
	{
		for ( size_t i = 0; i < s.size(); ++i )
			if ( s[i] >= 'A' && s[i] <= 'Z' )
				s[i] = (char)( s[i] - 'A' + 'a' );
		return s;
	}

	inline bool ModelHas( const Hit &h, const char *part )
	{
		return LowerStr( h.modelName ).find( part ) != std::string::npos ||
			LowerStr( h.entityName ).find( part ) != std::string::npos;
	}

	// Magyar akadálynév osztály + modell + entitásnév alapján.
	inline std::string NameHu( const Hit &h )
	{
		const std::string &c = h.className;
		if ( !h.hit )
			return "szabad út";
		if ( c == "worldspawn" || c.empty() )
		{
			if ( ModelHas( h, "fence" ) || ModelHas( h, "kerites" ) )
				return "kerítés";
			if ( ModelHas( h, "gate" ) || ModelHas( h, "kapu" ) )
				return "kapu";
			return "fal";
		}
		if ( ModelHas( h, "vendingmachine" ) ||
			ModelHas( h, "vending_machine" ) ||
			ModelHas( h, "soda_machine" ) || ModelHas( h, "vending" ) )
			return "üdítőautomata";
		if ( ModelHas( h, "fence" ) || ModelHas( h, "chainlink" ) )
			return "kerítés";
		if ( ModelHas( h, "railing" ) || ModelHas( h, "rail" ) ||
			ModelHas( h, "korlat" ) )
			return "korlát";
		if ( ModelHas( h, "gate" ) )
			return "kapu";
		if ( ModelHas( h, "crate" ) || ModelHas( h, "box" ) )
			return "láda";
		if ( ModelHas( h, "barrel" ) || ModelHas( h, "oildrum" ) )
			return "hordó";
		if ( ModelHas( h, "train" ) || ModelHas( h, "tram" ) )
			return "vonat";
		if ( ModelHas( h, "bench" ) )
			return "pad";
		if ( ModelHas( h, "table" ) || ModelHas( h, "desk" ) )
			return "asztal";
		if ( ModelHas( h, "chair" ) )
			return "szék";
		if ( ModelHas( h, "car" ) || ModelHas( h, "vehicle" ) )
			return "jármű";
		if ( ModelHas( h, "wall" ) || ModelHas( h, "concrete" ) ||
			ModelHas( h, "brick" ) )
			return "falrész";
		if ( ModelHas( h, "door" ) || AccessModScan::IsDoorClass( c ) )
			return "ajtó";
		if ( ModelHas( h, "ladder" ) || c == "func_useableladder" ||
			c == "func_ladder" )
			return "létra";
		if ( ModelHas( h, "plank" ) || ModelHas( h, "board" ) )
			return "deszka";
		if ( ModelHas( h, "rock" ) || ModelHas( h, "rubble" ) )
			return "törmelék";
		// NPC, fegyver, használható: a szkenner szótára.
		AccessModScan::Object o;
		o.className = c;
		o.entityName = h.entityName;
		o.modelName = h.modelName;
		o.health = 100;
		std::string name = AccessModScan::NameHu( o );
		if ( name.find( "ismeretlen" ) == std::string::npos )
			return name;
		if ( AccessModScan::StartsWithStr( c, "func_" ) )
			return "falrész vagy szerkezet";
		if ( AccessModScan::StartsWithStr( c, "prop_" ) )
			return "tárgy";
		return "akadály";
	}

	inline std::string DescribeHu( const Hit &h, const char *whereHu )
	{
		if ( !h.hit )
			return std::string( whereHu ) + " szabad az út.";
		char buf[512];
		float d = h.distanceMeters;
		if ( d < 0.6f )
			snprintf( buf, sizeof( buf ), "%s közvetlenül előtted: %s.",
				whereHu, NameHu( h ).c_str() );
		else
			snprintf( buf, sizeof( buf ), "%s %s, körülbelül %.1f méterre.",
				whereHu, NameHu( h ).c_str(), d );
		return buf;
	}

	// Lekérdezés (O billentyű): mi van előttem, és merre szabad.
	inline std::string QueryHu( const Hit &front, const Hit &left,
		const Hit &right )
	{
		std::string out = DescribeHu( front, "Előtted" );
		bool leftFree = !left.hit || left.distanceMeters > 3.0f;
		bool rightFree = !right.hit || right.distanceMeters > 3.0f;
		if ( front.hit && front.distanceMeters <= 3.0f )
		{
			if ( leftFree && rightFree )
				out += " Balra és jobbra is szabadabb az út.";
			else if ( leftFree )
				out += " Balra szabadabb az út.";
			else if ( rightFree )
				out += " Jobbra szabadabb az út.";
			else
				out += " Balra: " + NameHu( left ) + ", jobbra: " +
					NameHu( right ) + ".";
		}
		return out;
	}

	// Ütközés bemondása szabad iránnyal.
	inline std::string CollisionHu( const Hit &front, const Hit &left,
		const Hit &right )
	{
		std::string out = "Nekiütköztél: " + NameHu( front ) + ".";
		bool leftFree = !left.hit || left.distanceMeters > 2.5f;
		bool rightFree = !right.hit || right.distanceMeters > 2.5f;
		if ( leftFree && rightFree )
			out += " Szabad út balra és jobbra is; fordulj oldalra, "
				"vagy lépj hátra.";
		else if ( leftFree )
			out += " Szabad út balra.";
		else if ( rightFree )
			out += " Szabad út jobbra.";
		else
			out += " Balra " + NameHu( left ) + ", jobbra " +
				NameHu( right ) + " van; lépj hátra az S billentyűvel.";
		return out;
	}

	// Automatikus közeledés-bemondás spamvédelemmel: csak ha az
	// akadály közel van, és vagy új, vagy jelentősen közelebb került,
	// és eltelt a minimális időköz.
	class Announcer
	{
	public:
		Announcer() : m_lastTime( -1000.0 ), m_lastDistance( 1e9f ) {}

		bool ShouldAnnounce( const Hit &front, double now,
			double minInterval = 4.0, float maxDistance = 3.5f )
		{
			if ( !front.hit || front.distanceMeters > maxDistance )
			{
				if ( !front.hit )
				{
					m_lastName.clear();
					m_lastDistance = 1e9f;
				}
				return false;
			}
			std::string name = NameHu( front );
			bool isNew = name != m_lastName;
			bool muchCloser = front.distanceMeters <
				m_lastDistance - 1.0f;
			if ( now - m_lastTime < minInterval && !muchCloser )
				return false;
			if ( !isNew && !muchCloser &&
				now - m_lastTime < minInterval * 2.0 )
				return false;
			m_lastName = name;
			m_lastDistance = front.distanceMeters;
			m_lastTime = now;
			return true;
		}

		void Reset()
		{
			m_lastName.clear();
			m_lastTime = -1000.0;
			m_lastDistance = 1e9f;
		}

	private:
		std::string m_lastName;
		double m_lastTime;
		float m_lastDistance;
	};
}
