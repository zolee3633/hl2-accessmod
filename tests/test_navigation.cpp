// Odavezetés-logika egységtesztje (motorfüggetlen): A* mintagráfon,
// waypoint-gráf építés, .ain fejlécellenőrzés, mozgásállapotgép
// (haladás, ajtó/lift/létra, elakadás-helyreállítás, jelenetszünet).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_navigation.cpp -o /tmp/test_navigation && /tmp/test_navigation
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "navigation.h"

using namespace AccessModNav;

static bool Contains( const std::string &text, const char *part )
{
	return text.find( part ) != std::string::npos;
}

// Mintagráf (Source egység, 39,37 egység = 1 méter):
//   0 (0,0) --- 1 (400,0) --- 2 (800,0) --- 3 (800,400) cél környéke
//     |           |                             |
//   4 (0,400) - 5 (400,400) ------------------ 6 (800,800)
// Az alsó út (0-1-2-3) rövidebb, mint a felső kerülő.
static Graph MakeSampleGraph()
{
	Graph g;
	g.AddNode( Vec3( 0, 0, 0 ) );       // 0
	g.AddNode( Vec3( 400, 0, 0 ) );     // 1
	g.AddNode( Vec3( 800, 0, 0 ) );     // 2
	g.AddNode( Vec3( 800, 400, 0 ) );   // 3
	g.AddNode( Vec3( 0, 400, 0 ) );     // 4
	g.AddNode( Vec3( 400, 400, 0 ) );   // 5
	g.AddNode( Vec3( 800, 800, 0 ) );   // 6
	g.AddLink( 0, 1 );
	g.AddLink( 1, 2 );
	g.AddLink( 2, 3 );
	g.AddLink( 0, 4 );
	g.AddLink( 4, 5 );
	g.AddLink( 5, 3 );
	g.AddLink( 3, 6 );
	return g;
}

int main()
{
	// A* a rövidebb utat találja meg.
	{
		Graph g = MakeSampleGraph();
		PathResult p = FindPath( g, 0, 3, std::vector<int>() );
		assert( p.found );
		assert( p.nodeIds.size() == 4 );
		assert( p.nodeIds[0] == 0 && p.nodeIds[1] == 1 &&
			p.nodeIds[2] == 2 && p.nodeIds[3] == 3 );
		assert( p.waypoints.back().kind == WP_GOAL );
		// Kizárt node esetén kerülő úton megy (elakadás utáni újratervezés).
		std::vector<int> blocked;
		blocked.push_back( 1 );
		PathResult detour = FindPath( g, 0, 3, blocked );
		assert( detour.found );
		assert( detour.nodeIds.size() == 4 );
		assert( detour.nodeIds[1] == 4 && detour.nodeIds[2] == 5 );
		// Elzárt cél: nincs út.
		std::vector<int> blockedAll;
		blockedAll.push_back( 2 );
		blockedAll.push_back( 5 );
		blockedAll.push_back( 6 );
		assert( !FindPath( g, 0, 3, blockedAll ).found );
		// Pontok közötti útvonal a pontos céllal zárul.
		PathResult pp = FindPathBetweenPoints( g, Vec3( 10, 10, 0 ),
			Vec3( 820, 420, 0 ) );
		assert( pp.found );
		assert( pp.waypoints.back().pos.x == 820.0f );
		// Üres gráf: egyenes vonalú tartalék vezetés.
		Graph empty;
		PathResult beacon = FindPathBetweenPoints( empty, Vec3( 0, 0, 0 ),
			Vec3( 400, 0, 0 ) );
		assert( beacon.found && beacon.waypoints.size() == 1 );
	}

	// Waypoint-gráf építése pontokból (küldetés target_pos tartalék).
	{
		std::vector<Waypoint> points;
		points.push_back( Waypoint( Vec3( 0, 0, 0 ), WP_NORMAL ) );
		points.push_back( Waypoint( Vec3( 400, 0, 0 ), WP_DOOR ) );
		points.push_back( Waypoint( Vec3( 800, 0, 0 ), WP_GOAL ) );
		points.push_back( Waypoint( Vec3( 5000, 5000, 0 ), WP_NORMAL ) );
		Graph g = BuildGraphFromPoints( points, 600.0f );
		PathResult p = FindPathBetweenPoints( g, Vec3( 0, 0, 0 ),
			Vec3( 800, 0, 0 ) );
		assert( p.found );
		assert( p.waypoints.size() >= 2 );
		// A távoli, láncon kívüli pont nem kapcsolódik be feleslegesen:
		// a 0 node-ról csak a szomszédok érhetők el közvetlenül.
		assert( g.EdgesFrom( 0 ).size() == 1 );
	}

	// .ain fejléc diagnosztika (node-okat nem fejtünk vissza).
	{
		unsigned char good[8] = { 37, 0, 0, 0, 12, 0, 0, 0 };
		AinInfo info = ParseAinHeader( good, sizeof( good ) );
		assert( info.plausible && info.fileVersion == 37 &&
			info.mapVersion == 12 );
		unsigned char junk[8] = { 'P', 'K', 3, 4, 0, 0, 0, 0 };
		assert( !ParseAinHeader( junk, sizeof( junk ) ).plausible );
		assert( !ParseAinHeader( good, 4 ).plausible );
		assert( !ParseAinHeader( NULL, 0 ).plausible );
	}

	// Mozgásállapotgép: indulás, haladás, megérkezés.
	{
		Controller c;
		Vec3 start( 0, 0, 0 );
		std::string msg = c.BeginPlanning( Vec3( 800, 0, 0 ),
			"a következő feladat célja", 0.0 );
		assert( Contains( msg, "Odavezetés indul" ) );
		assert( c.GetState() == STATE_PLANNING );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 400, 0, 0 ), WP_NORMAL ) );
		path.push_back( Waypoint( Vec3( 800, 0, 0 ), WP_GOAL ) );
		msg = c.SetPath( path, 0.0, start );
		assert( Contains( msg, "Útvonal kész" ) );
		assert( c.GetState() == STATE_MOVING );
		Decision d = c.Update( 0.1, start, 0.0f, false );
		assert( d.forward && d.hasDesiredYaw );
		assert( d.desiredYawDeg > -1.0f && d.desiredYawDeg < 1.0f );
		// Útpont elérése, majd cél elérése.
		d = c.Update( 1.0, Vec3( 400, 0, 0 ), 0.0f, false );
		assert( c.WaypointIndex() == 1 );
		d = c.Update( 2.0, Vec3( 800, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_ARRIVED );
		assert( Contains( d.messageHu, "Megérkeztél" ) );
		assert( !c.IsActive() );
	}

	// Nincs útvonal: hiba bemondva, nem indul mozgás.
	{
		Controller c;
		c.BeginPlanning( Vec3( 800, 0, 0 ), "Alyx", 0.0 );
		std::string msg = c.SetPath( std::vector<Waypoint>(), 0.0,
			Vec3( 0, 0, 0 ) );
		assert( c.GetState() == STATE_FAILED );
		assert( Contains( msg, "Nem találtam járható útvonalat" ) );
	}

	// Ajtó, lift, létra állapotok.
	{
		Controller c;
		c.BeginPlanning( Vec3( 1200, 0, 0 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 400, 0, 0 ), WP_DOOR ) );
		path.push_back( Waypoint( Vec3( 800, 0, 0 ), WP_LIFT ) );
		path.push_back( Waypoint( Vec3( 1200, 0, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		Decision d = c.Update( 1.0, Vec3( 400, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_DOOR );
		assert( Contains( d.messageHu, "Ajtó előtt állsz" ) );
		d = c.Update( 1.1, Vec3( 400, 0, 0 ), 0.0f, false );
		assert( d.use ); // használat-impulzus egyszer
		d = c.Update( 1.2, Vec3( 400, 0, 0 ), 0.0f, false );
		assert( !d.use );
		d = c.Update( 3.0, Vec3( 400, 0, 0 ), 0.0f, false ); // nyitás kész
		assert( c.GetState() == STATE_MOVING && c.WaypointIndex() == 1 );
		d = c.Update( 4.0, Vec3( 800, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_LIFT );
		assert( Contains( d.messageHu, "Lift" ) );
		d = c.Update( 9.0, Vec3( 800, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_MOVING && c.WaypointIndex() == 2 );
	}
	{
		Controller c;
		c.BeginPlanning( Vec3( 800, 0, 100 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 400, 0, 0 ), WP_LADDER ) );
		path.push_back( Waypoint( Vec3( 800, 0, 100 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		Decision d = c.Update( 1.0, Vec3( 400, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_LADDER );
		d = c.Update( 1.5, Vec3( 400, 0, 50 ), 0.0f, false );
		assert( d.forward && d.use );
		d = c.Update( 5.0, Vec3( 400, 0, 100 ), 0.0f, false );
		assert( c.GetState() == STATE_MOVING );
	}

	// Elakadás: megállás -> oldalazás -> ugrás -> haladás; ismételt
	// elakadásnál újratervezés kérése.
	{
		Controller c;
		c.Configure( 0.0 ); // haladásbemondás ki a teszthez
		c.BeginPlanning( Vec3( 2000, 0, 0 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 2000, 0, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		Decision d = c.Update( 0.1, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( d.forward );
		// Nem mozdulunk: 2,5 mp után elakadás-jelzés és megállás.
		d = c.Update( 3.0, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_STOP );
		assert( Contains( d.messageHu, "Elakadtam" ) );
		assert( !d.forward );
		d = c.Update( 3.6, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_STRAFE );
		d = c.Update( 3.7, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( d.strafeLeft || d.strafeRight );
		d = c.Update( 4.4, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_JUMP );
		d = c.Update( 4.5, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( d.jump && d.forward );
		d = c.Update( 5.2, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_MOVING );
		// Továbbra sem mozdulunk: második és harmadik elakadás után
		// újratervezést kér a vezérlő.
		bool replan = false;
		for ( double t = 5.3; t < 30.0 && !replan; t += 0.4 )
		{
			d = c.Update( t, Vec3( 0, 0, 0 ), 0.0f, false );
			if ( d.requestReplan )
			{
				replan = true;
				assert( Contains( d.messageHu, "új útvonalat tervezek" ) );
			}
		}
		assert( replan );
	}

	// Jelenet alatt szünet, utána folytatás; leállítás bemondva.
	{
		Controller c;
		c.BeginPlanning( Vec3( 2000, 0, 0 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 2000, 0, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		Decision d = c.Update( 1.0, Vec3( 100, 0, 0 ), 0.0f, true );
		assert( c.GetState() == STATE_PAUSED_SCENE );
		assert( Contains( d.messageHu, "szünetel" ) );
		assert( !d.forward );
		d = c.Update( 5.0, Vec3( 100, 0, 0 ), 0.0f, true );
		assert( d.messageHu.empty() ); // nem ismétel
		d = c.Update( 10.0, Vec3( 100, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_MOVING );
		assert( Contains( d.messageHu, "folytatódik" ) );
		assert( Contains( c.Stop( true ), "leállítva" ) );
		assert( !c.IsActive() );
		assert( c.Stop( true ).empty() ); // inaktívnál csend
	}

	printf( "test_navigation: OK\n" );
	return 0;
}
