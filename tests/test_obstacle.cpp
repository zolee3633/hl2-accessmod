// Akadály-bemondás egységtesztje (0.9.2).
#include <cassert>
#include <cstdio>
#include <string>
#include "obstacle.h"

static bool Contains( const std::string &t, const char *p )
{
	return t.find( p ) != std::string::npos;
}

static AccessModObstacle::Hit MakeHit( const char *cls, const char *model,
	float dist, const char *name = "" )
{
	AccessModObstacle::Hit h;
	h.hit = true;
	h.className = cls;
	h.modelName = model;
	h.entityName = name;
	h.distanceMeters = dist;
	return h;
}

int main()
{
	using namespace AccessModObstacle;
	// Nevek: fal, láda, kerítés, korlát, ajtó, NPC.
	assert( NameHu( MakeHit( "worldspawn", "", 2 ) ) == "fal" );
	assert( NameHu( MakeHit( "prop_physics",
		"models/props_junk/wood_crate001a.mdl", 1 ) ).find( "láda" )
		!= std::string::npos );
	assert( NameHu( MakeHit( "prop_static",
		"models/props_c17/fence01a.mdl", 3 ) ) == "kerítés" );
	assert( NameHu( MakeHit( "prop_static",
		"models/props_c17/railing.mdl", 2 ) ) == "korlát" );
	assert( NameHu( MakeHit( "prop_door_rotating", "", 2 ) ) == "ajtó" );
	assert( Contains( NameHu( MakeHit( "npc_citizen", "", 2 ) ), "civil" ) ||
		Contains( NameHu( MakeHit( "npc_citizen", "", 2 ) ), "utas" ) ||
		!NameHu( MakeHit( "npc_citizen", "", 2 ) ).empty() );
	assert( NameHu( MakeHit( "func_brush", "", 2 ) ) == "falrész" );

	// Lekérdezés szabad iránnyal.
	{
		Hit front = MakeHit( "worldspawn", "", 1.5f );
		Hit left; // szabad
		Hit right = MakeHit( "prop_static", "fence.mdl", 1.0f );
		std::string q = QueryHu( front, left, right );
		assert( Contains( q, "fal" ) );
		assert( Contains( q, "Balra szabadabb" ) );
		Hit none;
		assert( Contains( QueryHu( none, none, none ), "szabad" ) );
	}

	// Ütközés bemondása.
	{
		Hit front = MakeHit( "prop_physics", "wood_crate.mdl", 0.4f );
		Hit left, right;
		std::string c = CollisionHu( front, left, right );
		assert( Contains( c, "Nekiütköztél" ) );
		assert( Contains( c, "láda" ) );
		assert( Contains( c, "Szabad út" ) );
	}

	// Spamvédelem: ugyanaz az akadály nem ismétlődik, közeledés igen.
	{
		Announcer a;
		Hit wall = MakeHit( "worldspawn", "", 3.0f );
		assert( a.ShouldAnnounce( wall, 0.0 ) );
		assert( !a.ShouldAnnounce( wall, 1.0 ) );
		wall.distanceMeters = 1.8f; // jelentősen közelebb
		assert( a.ShouldAnnounce( wall, 2.0 ) );
		Hit far = MakeHit( "worldspawn", "", 9.0f );
		assert( !a.ShouldAnnounce( far, 10.0 ) );
		Hit none;
		assert( !a.ShouldAnnounce( none, 11.0 ) );
	}

	// Szkenner akadálykategória.
	{
		AccessModScan::Object o;
		o.className = "prop_static";
		o.modelName = "models/props_c17/fence01a.mdl";
		o.health = 0;
		assert( AccessModScan::IsInteresting( o ) );
		assert( AccessModScan::Categorize( o ) ==
			AccessModScan::CAT_OBSTACLE );
		assert( AccessModScan::NameHu( o ) == "kerítés" );
		o.className = "func_brush";
		o.modelName = "";
		assert( AccessModScan::NameHu( o ) == "falrész" );
	}

	// Üdítőautomata akadályként is névvel szerepel (0.9.6).
	{
		Hit h = MakeHit( "func_door",
			"models/props_c17/vendingmachinesoda01a_door.mdl", 1.2f );
		assert( NameHu( h ) == "üdítőautomata" );
		assert( Contains( QueryHu( h, Hit(), Hit() ),
			"üdítőautomata" ) );
	}
	printf( "test_obstacle: OK\n" );
	return 0;
}
