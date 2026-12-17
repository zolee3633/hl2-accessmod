// Célpontválasztó/célzáslogika egységtesztje (motorfüggetlen).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_targeting.cpp -o /tmp/test_targeting && /tmp/test_targeting
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "targeting.h"
#include "key_bindings.h"

using namespace AccessModTarget;

static bool Contains( const std::string &text, const char *part )
{
	return text.find( part ) != std::string::npos;
}

static Candidate Make( int id, const char *cls, float dist, float bearing,
	int health, bool hostile = true, bool visible = true )
{
	Candidate c;
	c.id = id;
	c.className = cls;
	c.distanceMeters = dist;
	c.bearingDeg = bearing;
	c.health = health;
	c.maxHealth = 100;
	c.hostile = hostile;
	c.visible = visible;
	return c;
}

int main()
{
	// Magyar nevek és irányok.
	assert( NameHu( Make( 1, "npc_zombine", 8, 0, 65 ) ) == "zombine" );
	assert( NameHu( Make( 1, "npc_combine_s", 8, 0, 65 ) ) == "Combine katona" );
	assert( DirectionHu( 0 ) == "előtted" );
	assert( DirectionHu( 45 ) == "előtted jobbra" );
	assert( DirectionHu( -90 ) == "balra" );
	assert( DirectionHu( 180 ) == "mögötted" );
	assert( DirectionHu( -170 ) == "mögötted" );
	std::string desc = DescribeHu( Make( 1, "npc_zombine", 8.4f, 40, 65 ) );
	assert( Contains( desc, "zombine, 8 méter, előtted jobbra, életerő 65" ) );

	// Barátok (Alyx, Barney, civilek) soha nem célpontok, akkor sem,
	// ha a viszonyadat tévesen ellenségest jelezne.
	{
		Selector s;
		std::vector<Candidate> snap;
		snap.push_back( Make( 1, "npc_alyx", 3, 0, 100, true ) );
		snap.push_back( Make( 2, "npc_barney", 4, 0, 100, true ) );
		snap.push_back( Make( 3, "npc_citizen", 5, 0, 100, true ) );
		Candidate friendly = Make( 4, "npc_antlion", 6, 0, 100, false );
		friendly.friendly = true;
		snap.push_back( friendly );
		s.Update( snap );
		assert( s.Ordered().empty() );
		assert( Contains( s.Cycle( 1 ), "Nincs látható ellenség" ) );
		assert( !s.HasTarget() );
	}

	// Prioritás: támadó ellenség elöl, utána küldetéscél, majd a
	// legközelebbi fenyegetés; láthatatlan és halott kimarad.
	{
		Selector s;
		std::vector<Candidate> snap;
		snap.push_back( Make( 10, "npc_zombie", 5, 0, 100 ) );        // közeli, passzív
		Candidate attacker = Make( 11, "npc_combine_s", 20, 30, 100 );
		attacker.attacking = true;
		snap.push_back( attacker );                                    // támadó
		Candidate mission = Make( 12, "npc_hunter", 10, -20, 100 );
		mission.missionObjective = true;
		snap.push_back( mission );                                     // küldetéscél
		snap.push_back( Make( 13, "npc_zombie", 2, 0, 100, true, false ) ); // láthatatlan
		snap.push_back( Make( 14, "npc_zombie", 2, 0, 0 ) );          // halott
		s.Update( snap );
		assert( s.Ordered().size() == 3 );
		assert( s.Ordered()[0].id == 11 );
		assert( s.Ordered()[1].id == 12 );
		assert( s.Ordered()[2].id == 10 );

		// T: következő, körbejárva; Shift+T: előző.
		std::string msg = s.Cycle( 1 );
		assert( s.CurrentId() == 11 );
		assert( Contains( msg, "Célpont rögzítve: Combine katona" ) );
		assert( Contains( msg, "téged támad" ) );
		assert( Contains( msg, "(1/3)" ) );
		s.Cycle( 1 );
		assert( s.CurrentId() == 12 );
		s.Cycle( 1 );
		assert( s.CurrentId() == 10 );
		s.Cycle( 1 ); // körbeér
		assert( s.CurrentId() == 11 );
		s.Cycle( -1 ); // előző: az utolsó
		assert( s.CurrentId() == 10 );

		// Elengedés külön paranccsal, bemondva.
		msg = s.Release();
		assert( !s.HasTarget() );
		assert( Contains( msg, "Célpont elengedve: zombi" ) );
		assert( Contains( s.Release(), "Nincs rögzített célpont" ) );
	}

	// Találat, ölés és célpontvesztés eseményei.
	{
		Selector s;
		std::vector<Candidate> snap;
		snap.push_back( Make( 20, "npc_zombine", 8, 10, 65 ) );
		s.Update( snap );
		s.Cycle( 1 );
		assert( s.CurrentId() == 20 );

		snap[0].health = 40; // találat
		Events ev = s.Update( snap );
		assert( ev.hit && !ev.killed && !ev.lost );
		assert( ev.nameHu == "zombine" && ev.health == 40 );
		assert( s.HasTarget() );

		ev = s.Update( snap ); // változatlan: nincs ismételt találatjelzés
		assert( !ev.hit );

		snap[0].health = 0; // meghalt, a pillanatképben halottként szerepel
		ev = s.Update( snap );
		assert( ev.killed && !ev.lost );
		assert( !s.HasTarget() );
	}

	{
		Selector s;
		std::vector<Candidate> snap;
		snap.push_back( Make( 21, "npc_zombie", 6, 0, 80 ) );
		s.Update( snap );
		s.Cycle( 1 );
		snap[0].visible = false; // eltűnt a fal mögé
		Events ev = s.Update( snap );
		assert( ev.lost && !ev.killed );
		assert( ev.nameHu == "zombi" );
		assert( !s.HasTarget() );

		// Üres pillanatkép: szintén vesztés, névvel.
		snap[0].visible = true;
		s.Update( snap );
		s.Cycle( 1 );
		ev = s.Update( std::vector<Candidate>() );
		assert( ev.lost && ev.nameHu == "zombi" );
	}

	// Célzási módok fokozatai és az automatikus tűzharc kapcsolói.
	{
		// 0: csak bemondás, nem fordul, nem lő.
		AimDecision d = DecideAim( 0, true, true, true, 0, 30, false );
		assert( d.turnStrength == 0.0f && !d.fire );
		// 1: rásegítés, a játékos lő (auto_fire mellett sem tüzel).
		d = DecideAim( 1, true, true, true, 0, 30, false );
		assert( d.turnStrength > 0.0f && d.turnStrength < 1.0f && !d.fire );
		// 2: teljes automatikus célzás, tüzelés csak külön kapcsolóval.
		d = DecideAim( 2, false, true, true, 0, 30, false );
		assert( d.turnStrength == 1.0f && !d.fire );
		d = DecideAim( 2, true, true, true, 3, 30, false );
		assert( d.fire );
		// 3: automatikus tűzharc, de a külön kapcsoló biztonsági zár.
		d = DecideAim( 3, false, true, true, 0, 30, false );
		assert( !d.fire );
		d = DecideAim( 3, true, true, true, 0, 30, false );
		assert( d.fire );
		// Nagy szöghiba, üres tár, újratöltés, láthatatlan célpont: nincs tűz.
		assert( !DecideAim( 3, true, true, true, 20, 30, false ).fire );
		d = DecideAim( 3, true, true, true, 0, 0, false );
		assert( !d.fire && d.reloadNeeded );
		assert( !DecideAim( 3, true, true, true, 0, 30, true ).fire );
		assert( !DecideAim( 3, true, true, false, 0, 30, false ).fire );
		assert( !DecideAim( 3, true, false, true, 0, 30, false ).fire );
		assert( ModeNameHu( 0 ) == "csak bemondás" );
		assert( ModeNameHu( 3 ) == "automatikus tűzharc" );
	}

	// Újratöltés-jelzés: egyszer szól, nem ismétel.
	{
		ReloadMonitor r;
		assert( r.Update( true, 5, false ) == ReloadMonitor::EVENT_NONE );
		assert( r.Update( true, 0, false ) == ReloadMonitor::EVENT_EMPTY );
		assert( r.Update( true, 0, false ) == ReloadMonitor::EVENT_NONE );
		assert( r.Update( true, 0, true ) == ReloadMonitor::EVENT_RELOADING );
		assert( r.Update( true, 0, true ) == ReloadMonitor::EVENT_NONE );
		assert( r.Update( true, 30, false ) == ReloadMonitor::EVENT_READY );
		// Célpont nélkül nincs jelzés.
		ReloadMonitor r2;
		assert( r2.Update( false, 0, false ) == ReloadMonitor::EVENT_NONE );
		assert( r2.Update( false, 0, true ) == ReloadMonitor::EVENT_NONE );
	}

	// A célzás műveletei a billentyűbeállító menüben is szerepelnek,
	// alapértelmezett billentyűkkel, duplikátum nélkül.
	{
		using namespace AccessModKeys;
		Layout layout;
		int target = FindAction( "accessmod_target" );
		int prev = FindAction( "accessmod_target_prev" );
		int release = FindAction( "accessmod_target_release" );
		int mode = FindAction( "accessmod_combat_mode" );
		assert( target >= 0 && prev >= 0 && release >= 0 && mode >= 0 );
		assert( layout.KeyFor( target ) == "T" );
		assert( layout.KeyFor( release ) == "U" );
		assert( layout.KeyFor( mode ) == "K" );
		// Előző célpont alapból Shift+T (a célzásparancs érzékeli),
		// külön billentyűre is tehető.
		assert( layout.KeyFor( prev ).empty() );
		for ( int i = 0; i < ActionCount(); ++i )
		{
			std::string key = layout.KeyFor( i );
			if ( !key.empty() )
				assert( layout.ActionForKey( key ) == i );
		}
		// Átköthető, és a profilba is bekerül.
		layout.SetKeyRaw( target, "G" );
		assert( Contains( layout.SerializeCfg(),
			"bind \"G\" \"accessmod_target\"" ) );
	}

	printf( "test_targeting: OK\n" );
	return 0;
}
