// Objektumszkenner-logika egységtesztje (motorfüggetlen).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_scanner.cpp -o /tmp/test_scanner && /tmp/test_scanner
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "scanner.h"
#include "key_bindings.h"

using namespace AccessModScan;

static bool Contains( const std::string &text, const char *part )
{
	return text.find( part ) != std::string::npos;
}

static Object Make( int id, const char *cls, float dist, float bearing,
	int health = 100 )
{
	Object o;
	o.id = id;
	o.className = cls;
	o.distanceMeters = dist;
	o.bearingDeg = bearing;
	o.health = health;
	o.maxHealth = 100;
	o.visible = true;
	return o;
}

int main()
{
	// Magyar névszótár és tartalék ismeretlen osztályra.
	assert( NameHu( Make( 1, "npc_zombie", 5, 0 ) ) == "zombi" );
	assert( NameHu( Make( 1, "npc_zombine", 5, 0 ) ) == "zombine" );
	assert( NameHu( Make( 1, "npc_combine_s", 5, 0 ) ) == "Combine katona" );
	assert( NameHu( Make( 1, "npc_alyx", 5, 0 ) ) == "Alyx" );
	assert( NameHu( Make( 1, "npc_barney", 5, 0 ) ) == "Barney" );
	assert( NameHu( Make( 1, "npc_citizen", 5, 0 ) ) == "civil" );
	assert( NameHu( Make( 1, "prop_door_rotating", 5, 0, 0 ) ) == "ajtó" );
	assert( NameHu( Make( 1, "func_button", 5, 0, 0 ) ) == "kapcsoló" );
	assert( NameHu( Make( 1, "item_healthkit", 5, 0, 0 ) ) == "elsősegélycsomag" );
	assert( NameHu( Make( 1, "item_ammo_smg1", 5, 0, 0 ) ) == "lőszer" );
	assert( NameHu( Make( 1, "weapon_shotgun", 5, 0, 0 ) ) == "sörétes puska" );
	{
		Object barrel = Make( 1, "prop_physics", 5, 0, 0 );
		barrel.modelName = "models/props_c17/oildrum001_explosive.mdl";
		assert( NameHu( barrel ) .find( "robbanó hordó" ) != std::string::npos );
		assert( Categorize( barrel ) == CAT_HAZARD );
	}
	assert( Contains( NameHu( Make( 1, "func_xyz_abc", 5, 0, 0 ) ),
		"ismeretlen (func xyz abc)" ) );

	// Kategorizálás.
	assert( Categorize( Make( 1, "npc_alyx", 5, 0 ) ) == CAT_ALLY );
	assert( Categorize( Make( 1, "npc_citizen", 5, 0 ) ) == CAT_ALLY );
	assert( Categorize( Make( 1, "npc_zombie", 5, 0 ) ) == CAT_ENEMY );
	assert( Categorize( Make( 1, "npc_turret_floor", 5, 0 ) ) == CAT_HAZARD );
	assert( Categorize( Make( 1, "prop_door_rotating", 5, 0, 0 ) ) == CAT_DOOR );
	assert( Categorize( Make( 1, "func_button", 5, 0, 0 ) ) == CAT_USABLE );
	assert( Categorize( Make( 1, "item_healthcharger", 5, 0, 0 ) ) == CAT_USABLE );
	assert( Categorize( Make( 1, "item_healthvial", 5, 0, 0 ) ) == CAT_PICKUP );
	assert( Categorize( Make( 1, "weapon_pistol", 5, 0, 0 ) ) == CAT_PICKUP );
	{
		// Küldetéscél felülír: Alyx követendő célként jelenik meg.
		Object alyx = Make( 1, "npc_alyx", 5, 0 );
		alyx.missionObjective = true;
		alyx.friendly = true;
		assert( Categorize( alyx ) == CAT_OBJECTIVE );
		// Ellenséges viszony ismeretlen NPC-nél is ellenség.
		Object unknown = Make( 2, "npc_custom_thing", 5, 0 );
		unknown.hostile = true;
		assert( Categorize( unknown ) == CAT_ENEMY );
	}

	// Irány, óralap, magasságkülönbség.
	assert( DirectionHu( 0 ) == "előtted" );
	assert( DirectionHu( 45 ) == "előtted jobbra" );
	assert( DirectionHu( -135 ) == "mögötted balra" );
	assert( ClockHour( 0 ) == 12 );
	assert( ClockHour( 90 ) == 3 );
	assert( ClockHour( 180 ) == 6 );
	assert( ClockHour( -90 ) == 9 );
	assert( ClockHour( 45 ) == 2 );
	{
		Object o = Make( 1, "item_healthkit", 3.2f, -90, 0 );
		o.heightDiffMeters = 2.1f;
		std::string d = DescribeHu( o );
		assert( Contains( d, "elsősegélycsomag, 3 méter, balra, 9 óra irányban" ) );
		assert( Contains( d, "fölötted 2 méterrel" ) );
		Object low = Make( 2, "item_battery", 2, 0, 0 );
		low.heightDiffMeters = -0.4f; // nem jelentős: nem mondjuk be
		assert( !Contains( DescribeHu( low ), "alattad" ) );
		low.heightDiffMeters = -3.0f;
		assert( Contains( DescribeHu( low ), "alattad 3 méterrel" ) );
		Object hidden = Make( 3, "npc_zombie", 8, 30 );
		hidden.visible = false;
		hidden.attacking = true;
		assert( Contains( DescribeHu( hidden ), "téged támad" ) );
		assert( Contains( DescribeHu( hidden ), "fal mögött lehet" ) );
	}

	// Rendezés: küldetéscél elöl, támadó ellenség a passzív előtt,
	// halott NPC és távoli objektum kimarad.
	{
		std::vector<Object> snap;
		snap.push_back( Make( 10, "item_healthkit", 2, 0, 0 ) );
		snap.push_back( Make( 11, "npc_zombie", 5, 0 ) );
		Object attacker = Make( 12, "npc_combine_s", 20, 30 );
		attacker.attacking = true;
		snap.push_back( attacker );
		Object objective = Make( 13, "npc_alyx", 15, -20 );
		objective.missionObjective = true;
		snap.push_back( objective );
		snap.push_back( Make( 14, "npc_zombie", 3, 0, 0 ) ); // halott
		snap.push_back( Make( 15, "npc_zombie", 90, 0 ) );   // túl messze
		std::vector<Object> ordered = Sorted( snap, FILTER_ALL, 40.0f );
		assert( ordered.size() == 4 );
		assert( ordered[0].id == 13 );
		assert( ordered[1].id == 12 );
		assert( ordered[2].id == 11 );
		assert( ordered[3].id == 10 );
		// Szűrés kategóriára.
		std::vector<Object> enemies = Sorted( snap, CAT_ENEMY, 40.0f );
		assert( enemies.size() == 2 );
		assert( enemies[0].id == 12 );
	}

	// Áttekintés, körbejárás, szűrőváltás, ismétlésvédelem.
	{
		Scanner scanner;
		scanner.Configure( 40.0f, true );
		std::vector<Object> snap;
		snap.push_back( Make( 1, "npc_alyx", 6, -30 ) );
		snap.push_back( Make( 2, "npc_zombie", 8, 45 ) );
		snap.push_back( Make( 3, "npc_zombie", 12, 60 ) );
		snap.push_back( Make( 4, "prop_door_rotating", 4, 0, 0 ) );
		snap.push_back( Make( 5, "item_healthkit", 3, -90, 0 ) );
		scanner.Update( snap );

		std::string overview = scanner.OverviewHu( 100.0, true );
		assert( Contains( overview, "Környezet:" ) );
		assert( Contains( overview, "ellenségek: 2, legközelebbi: zombi, 8 méter" ) );
		assert( Contains( overview, "Emberek: 1. Alyx, 6 méter" ) );
		assert( Contains( overview, "ajtók: ajtó, 4 méter" ) );
		assert( Contains( overview, "felvehető tárgyak: elsősegélycsomag" ) );
		// Ismétlésvédelem: ugyanaz rövid időn belül nem szól újra,
		// kifejezett kérésre (force) igen.
		assert( scanner.OverviewHu( 101.0, false ).empty() );
		assert( !scanner.OverviewHu( 101.0, true ).empty() );
		assert( !scanner.OverviewHu( 110.0, false ).empty() );

		// Körbejárás: ellenség elöl (kategóriaprioritás), majd társ,
		// ajtó, tárgy; körbeér.
		assert( Contains( scanner.Cycle( 1 ), "zombi, 8 méter" ) );
		assert( Contains( scanner.Cycle( 1 ), "zombi, 12 méter" ) );
		assert( Contains( scanner.Cycle( 1 ), "Alyx" ) );
		assert( Contains( scanner.Cycle( -1 ), "zombi, 12 méter" ) );

		// Szűrőváltás: minden -> küldetéscél (üres) -> veszélyek ->
		// ellenségek; a körbejárás csak a szűrt listát járja.
		assert( Contains( scanner.CycleFilter(), "küldetéscél" ) );
		assert( Contains( scanner.Cycle( 1 ), "nincs objektum" ) );
		scanner.CycleFilter(); // veszélyek
		assert( Contains( scanner.CycleFilter(), "ellenségek" ) );
		assert( scanner.Ordered().size() == 2 );
		assert( Contains( scanner.Cycle( 1 ), "(1/2, ellenségek)" ) );
		// Végigjárva visszaér "minden"-re.
		for ( int i = 0; i < 6; ++i ) // akadályok kategóriával
			scanner.CycleFilter();
		assert( scanner.Filter() == FILTER_ALL );
	}

	// Üres környezet.
	{
		Scanner scanner;
		scanner.Update( std::vector<Object>() );
		assert( Contains( scanner.OverviewHu( 0.0, true ), "nincs bemondható objektum" ) );
		// Üres áttekintés oka is bemondható (0.9.4).
		assert( Contains( scanner.OverviewHu( 1.0, true,
			"Nyers entitás a kliensen: 0." ), "Nyers entitás" ) );
		assert( Contains( scanner.Cycle( 1 ), "nincs bemondható objektum" ) );
	}

	// Új billentyűműveletek a beállító menüben, ütközés nélkül.
	{
		int scan = AccessModKeys::FindAction( "accessmod_scan" );
		int filter = AccessModKeys::FindAction( "accessmod_scan_filter" );
		int nav = AccessModKeys::FindAction( "accessmod_nav_toggle" );
		assert( scan >= 0 && filter >= 0 && nav >= 0 );
		AccessModKeys::Layout layout;
		assert( layout.KeyFor( scan ) == "V" );
		assert( layout.KeyFor( filter ) == "N" );
		assert( layout.KeyFor( nav ) == "G" );
		// Nincs két művelet ugyanazon a billentyűn alapból.
		for ( int i = 0; i < AccessModKeys::ActionCount(); ++i )
		{
			std::string key = layout.KeyFor( i );
			if ( key.empty() )
				continue;
			assert( layout.ActionForKey( key ) == i );
		}
	}

		{
		Object barrel;
		barrel.className = "prop_physics";
		barrel.modelName = "models/props_c17/oildrum001.mdl";
		assert( IsMovableProp( barrel.className ) );
		assert( IsInteresting( barrel ) );
		assert( NameHu( barrel ).find( "mozgatható" ) != std::string::npos );
		Object gun;
		gun.className = "weapon_physcannon";
		assert( NameHu( gun ) == "gravitációs fegyver" );
	}
	{
		// HEV ruha és felvehető tárgyak a szkennerben.
		Object suit;
		suit.className = "item_suit";
		assert( IsInteresting( suit ) );
		assert( Categorize( suit ) == CAT_PICKUP );
		assert( NameHu( suit ) == "HEV ruha" );
		Object suitProp;
		suitProp.className = "prop_dynamic";
		suitProp.modelName = "models/player/hev_suit.mdl";
		assert( Categorize( suitProp ) == CAT_PICKUP );
		assert( NameHu( suitProp ) == "HEV ruha" );
		const char *pickups[] = { "item_healthkit", "item_healthvial",
			"item_battery", "item_ammo_pistol", "weapon_crowbar",
			"weapon_pistol", "item_suitcharger", "item_healthcharger" };
		for ( int i = 0; i < 8; ++i )
		{
			Object o;
			o.className = pickups[i];
			assert( IsInteresting( o ) );
			assert( !NameHu( o ).empty() );
		}
	}

	// Emberek kiemelt csoportja és kliensoldali osztálynév-leképezés
	// (0.9.4): civilek, rendőr, Alyx, Barney, Kleiner névvel elöl.
	{
		assert( IsPersonClass( "npc_citizen" ) );
		assert( IsPersonClass( "npc_metropolice" ) );
		assert( IsPersonClass( "npc_alyx" ) );
		assert( IsPersonClass( "npc_barney" ) );
		assert( IsPersonClass( "npc_kleiner" ) );
		assert( !IsPersonClass( "npc_zombie" ) );
		assert( NormalizeClientClassName( "CNPC_Alyx", "" ) == "npc_alyx" );
		assert( NormalizeClientClassName( "CBaseFlex", "models/alyx.mdl" ) == "npc_alyx" );
		assert( NormalizeClientClassName( "CBaseFlex", "models/barney.mdl" ) == "npc_barney" );
		assert( NormalizeClientClassName( "CBaseFlex", "models/kleiner.mdl" ) == "npc_kleiner" );
		assert( NormalizeClientClassName( "CNPC_Metropolice", "" ) == "npc_metropolice" );
		assert( NormalizeClientClassName( "CNPC_Citizen", "" ) == "npc_citizen" );
		assert( NormalizeClientClassName( "CPhysicsProp", "models/props_c17/oildrum001.mdl" ) == "prop_physics" );
		assert( NormalizeClientClassName( "CPropDoorRotating", "" ) == "prop_door_rotating" );
		assert( NormalizeClientClassName( "CItem_HealthKit", "" ) == "item_healthkit" );
		assert( NormalizeClientClassName( "CNPC_CombineS", "" ) == "npc_combine_s" );
		Scanner scanner;
		scanner.Configure( 40.0f, true );
		std::vector<Object> snap;
		snap.push_back( Make( 1, "npc_citizen", 3, 0 ) );
		snap.push_back( Make( 2, "npc_metropolice", 5, 30 ) );
		snap.push_back( Make( 3, "npc_alyx", 7, -30 ) );
		snap.push_back( Make( 4, "npc_barney", 9, 60 ) );
		snap.push_back( Make( 5, "npc_kleiner", 11, -60 ) );
		snap.push_back( Make( 6, "prop_physics", 2, 0, 0 ) );
		scanner.Update( snap );
		std::string overview = scanner.OverviewHu( 0.0, true );
		assert( Contains( overview, "Emberek: 5." ) );
		assert( Contains( overview, "civil, 3 méter" ) );
		assert( Contains( overview, "Combine rendőr, 5 méter" ) );
		assert( Contains( overview, "Alyx, 7 méter" ) );
		assert( Contains( overview, "Barney, 9 méter" ) );
		assert( Contains( overview, "És még 1 ember" ) );
		// Emberek az akadályok előtt szerepelnek.
		assert( overview.find( "Emberek" ) < overview.find( "akadályok" ) );
		// Kiválasztás bemondása G/B útmutatással.
		assert( Contains( scanner.Cycle( 1 ), "G odavezet hozzá" ) );
	}

	{
		// Üdítőautomata (0.9.6): prop_physics és ajtóváltozat is,
		// modell alapján, használható kategóriában, küldetéscélként.
		Object vending = Make( 20, "prop_physics", 4, 10, 0 );
		vending.modelName = "models/props_c17/vendingmachinesoda01a.mdl";
		assert( IsVendingMachine( vending ) );
		assert( IsInteresting( vending ) );
		assert( Categorize( vending ) == CAT_USABLE );
		assert( NameHu( vending ) == "üdítőautomata" );
		assert( MatchesMissionTarget( vending, "vending_machine", "-" ) );
		Object secretDoor = Make( 21, "func_door", 5, 0, 0 );
		secretDoor.modelName =
			"models/props_c17/vendingmachinesoda01a_door.mdl";
		assert( IsVendingMachine( secretDoor ) );
		assert( NameHu( secretDoor ) == "üdítőautomata" );
		assert( MatchesMissionTarget( secretDoor, "vending_machine", "-" ) );
		vending.missionObjective = true;
		assert( Categorize( vending ) == CAT_OBJECTIVE );
		Scanner scanner;
		scanner.Configure( 40.0f, true );
		std::vector<Object> snap;
		snap.push_back( vending );
		snap.push_back( Make( 22, "npc_alyx", 6, -20 ) );
		scanner.Update( snap );
		std::string overview = scanner.OverviewHu( 0.0, true );
		assert( Contains( overview, "Küldetéscél: üdítőautomata" ) );
		assert( Contains( scanner.Cycle( 1 ), "üdítőautomata" ) );
	}
	printf( "test_scanner: OK\n" );
	return 0;
}
