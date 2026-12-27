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
		// Kizárt él (0.12.0 hull-ellenőrzés): a 1->2 él nélkül
		// kerülő úton megy, nem ugyanazt adja vissza.
		std::vector<std::pair<int, int> > blockedEdges;
		blockedEdges.push_back( std::make_pair( 1, 2 ) );
		PathResult edgeDetour = FindPath( g, 0, 3,
			std::vector<int>(), blockedEdges );
		assert( edgeDetour.found );
		for ( size_t i = 1; i < edgeDetour.nodeIds.size(); ++i )
			assert( !( edgeDetour.nodeIds[i - 1] == 1 &&
				edgeDetour.nodeIds[i] == 2 ) );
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
		assert( c.GetState() == STATE_RECOVER_BACK );
		d = c.Update( 4.2, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_STRAFE );
		d = c.Update( 4.3, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( d.strafeLeft || d.strafeRight );
		d = c.Update( 5.0, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_JUMP );
		d = c.Update( 5.1, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( d.jump && d.forward );
		d = c.Update( 5.8, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_MOVING );
		// Továbbra sem mozdulunk: második és harmadik elakadás után
		// újratervezést kér a vezérlő.
		bool replan = false;
		for ( double t = 5.9; t < 40.0 && !replan; t += 0.4 )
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

	
	// Szimulalt haladas: a vezérlő döntései alapján mozgó játékos
	// megérkezik a célhoz, a cél közelében lassít.
	{
		Controller c;
		c.Configure( 0.0 );
		c.BeginPlanning( Vec3( 1200, 400, 0 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 600, 0, 0 ), WP_NORMAL ) );
		path.push_back( Waypoint( Vec3( 1200, 400, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		Vec3 pos( 0, 0, 0 );
		float yaw = 0.0f;
		bool sawWalk = false;
		for ( double t = 0.0; t < 120.0 && c.IsActive(); t += 0.1 )
		{
			Decision d = c.Update( t, pos, yaw, false );
			if ( d.hasDesiredYaw )
			{
				float err = AngleDiffDeg( d.desiredYawDeg, yaw );
				float turn = err > 18.0f ? 18.0f : err < -18.0f ? -18.0f : err;
				yaw += turn;
			}
			if ( d.forward )
			{
				float speed = d.walk ? 60.0f : 180.0f; // egyseg/mp
				if ( d.walk ) sawWalk = true;
				float rad = yaw * 3.14159265f / 180.0f;
				pos.x += std::cos( rad ) * speed * 0.1f;
				pos.y += std::sin( rad ) * speed * 0.1f;
			}
		}
		assert( c.GetState() == STATE_ARRIVED );
		assert( sawWalk );
	}

	// Ismételt elakadás újratervezésekkel végül bemondott hibával áll le.
	{
		Controller c;
		c.Configure( 0.0 );
		c.BeginPlanning( Vec3( 2000, 0, 0 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 2000, 0, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		bool failed = false;
		for ( double t = 0.0; t < 300.0; t += 0.4 )
		{
			Decision d = c.Update( t, Vec3( 0, 0, 0 ), 0.0f, false );
			if ( d.requestReplan )
				c.SetPath( path, t, Vec3( 0, 0, 0 ), true );
			if ( c.GetState() == STATE_FAILED )
			{
				failed = true;
				assert( Contains( d.messageHu, "Nem tudok továbbjutni" ) ||
					Contains( d.messageHu, "Bolyongást" ) );
				break;
			}
		}
		assert( failed );
	}

	// Csendes újratervezés (követés) rövid bemondást ad.
	{
		Controller c;
		Vec3 player( 0, 0, 0 );
		std::string msg = c.BeginPlanning( Vec3( 800, 0, 0 ), "Alyx",
			0.0, &player, true );
		assert( msg.empty() );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 800, 0, 0 ), WP_GOAL ) );
		msg = c.SetPath( path, 0.0, player, true );
		assert( Contains( msg, "Új útvonal kész" ) );
	}

	// Tervezési időtúllépés: 3 mp után egyenes vonalú tartalék,
	// bemondással, csak egyszer (0.9.3).
	{
		Controller c;
		Vec3 player( 0, 0, 0 );
		c.BeginPlanning( Vec3( 800, 0, 0 ), "cél", 0.0, &player );
		Decision d = c.Update( 2.0, player, 0.0f, false );
		assert( !d.requestStraightLine );
		d = c.Update( 3.1, player, 0.0f, false );
		assert( d.requestStraightLine );
		assert( Contains( d.messageHu, "egyenes" ) );
		d = c.Update( 4.0, player, 0.0f, false );
		assert( !d.requestStraightLine );
	}

	// Bolyongás-észlelés (0.9.9): mozgunk körbe, a hátralévő
	// távolság nem csökken -> bemondott újratervezés, végül
	// bemondott leállás, nem végtelen körbejárás.
	{
		Controller c;
		c.Configure( 0.0 );
		c.BeginPlanning( Vec3( 4000, 0, 0 ), "peron", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 4000, 0, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		bool wanderReplan = false;
		bool failed = false;
		for ( double t = 0.0; t < 400.0; t += 0.5 )
		{
			// Körbe mozgás: a pozíció változik (nincs elakadás),
			// de a céltól való távolság nem csökken érdemben.
			float ang = (float)t * 0.9f;
			Vec3 pos( 200.0f * std::cos( ang ),
				200.0f * std::sin( ang ), 0.0f );
			Decision d = c.Update( t, pos, 0.0f, false );
			if ( d.requestReplan &&
				Contains( d.messageHu, "Bolyongást" ) )
			{
				wanderReplan = true;
				c.SetPath( path, t, pos, true );
			}
			if ( c.GetState() == STATE_FAILED )
			{
				failed = true;
				assert( Contains( d.messageHu, "Bolyongást" ) );
				break;
			}
		}
		assert( wanderReplan );
		assert( failed );
	}

	// Oldalirányú korrekció és hátralépéses helyreállítás (0.9.9).
	{
		Controller c;
		c.Configure( 0.0 );
		c.BeginPlanning( Vec3( 0, 2000, 0 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 0, 2000, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		// Cél balra (yaw 90), nézés előre (yaw 0): előre nincs
		// (szöghiba > 50), fordulás kell.
		Decision d = c.Update( 0.1, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( !d.forward && d.hasDesiredYaw );
		// Nézés 60 fok: szöghiba 30, előre lassan, oldalazás
		// nélkül (0.12.0: az átlós mozgás fal mentén csúsztatott).
		d = c.Update( 0.2, Vec3( 0, 0, 0 ), 60.0f, false );
		assert( d.forward && d.walk && !d.strafeLeft && !d.strafeRight );
		// Elakadás: stop -> hátralépés -> oldalazás -> ugrás.
		c.BeginPlanning( Vec3( 2000, 0, 0 ), "cél", 10.0 );
		std::vector<Waypoint> path2;
		path2.push_back( Waypoint( Vec3( 2000, 0, 0 ), WP_GOAL ) );
		c.SetPath( path2, 10.0, Vec3( 0, 0, 0 ) );
		d = c.Update( 13.0, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_STOP );
		d = c.Update( 13.6, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_BACK );
		d = c.Update( 13.7, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( d.backward && !d.forward );
		d = c.Update( 14.2, Vec3( 0, 0, 0 ), 0.0f, false );
		assert( c.GetState() == STATE_RECOVER_STRAFE );
	}

	// Elhaladt útpont kihagyása és bolyongás-számláló nullázása
	// valódi haladás után (vasútállomás-javítás).
	{
		Controller c;
		c.Configure( 0.0 );
		c.BeginPlanning( Vec3( 2000, 0, 0 ), "cél", 0.0 );
		std::vector<Waypoint> path;
		path.push_back( Waypoint( Vec3( 400, 0, 0 ), WP_NORMAL ) );
		path.push_back( Waypoint( Vec3( 500, 0, 0 ), WP_NORMAL ) );
		path.push_back( Waypoint( Vec3( 2000, 0, 0 ), WP_GOAL ) );
		c.SetPath( path, 0.0, Vec3( 0, 0, 0 ) );
		Vec3 cur;
		assert( c.CurrentWaypoint( cur ) && cur.x == 400.0f );
		// Az első útpont mellett elhaladtunk, a második közelebb van.
		Decision d = c.Update( 1.0, Vec3( 470, 0, 0 ), 0.0f, false );
		assert( c.WaypointIndex() == 1 );
		(void)d;
	}

	printf( "test_navigation: OK\n" );
	return 0;
}
