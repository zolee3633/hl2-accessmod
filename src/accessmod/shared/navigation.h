// Automatikus odavezetés motorfüggetlen logikája: A* útvonaltervezés
// node-gráfon és mozgásvezérlő állapotgép (ajtó/lift/létra, elakadás-
// helyreállítás lépcsőkben, jelenet alatti szünet).
//
// Útvonaltervezés megközelítése (őszinte állapot):
//  - Elsődleges terv: szerveroldalon a motorba betöltött AI node-graph
//    (CAI_Network) node-jait és kapcsolatait olvassuk, és ezen fut az
//    itteni A*. A node-graphot a pálya .ain fájlja tartalmazza
//    (maps/graphs/<pálya>.ain), de a .ain közvetlen fájlformátuma
//    verziófüggő és nincs dokumentálva, ezért a fájlt NEM parszoljuk
//    élesben: a motor már betöltötte, az ő adatszerkezetéből olvasunk.
//    Az SDK-beli pontos API (ai_network.h, CAI_Node, kapcsolatok) a
//    Windows-buildkor igazolandó; a szerveroldali váz ezt jelöli.
//    A ParseAinHeader() csak diagnosztikai ellenőrzésre való (létezik-e
//    .ain, milyen verzió), node-okat nem fejt vissza.
//  - Tartalék: waypoint-gráf a küldetéslépések target_pos pontjaiból,
//    ajtó-/használható entitások pozícióiból és a diagnosztikai
//    entitásnaplóból (BuildGraphFromPoints). Ez node-graph nélkül is
//    ad útvonalat, egyenes szakaszokkal és elakadás-kezeléssel.
//
// Mozgásvezérlés megközelítése:
//  - Végleges terv: kliensoldali CreateMove hook, a CUserCmd mezőinek
//    írása (viewangles, forwardmove/sidemove, buttons: IN_JUMP,
//    IN_USE stb.), ahogy a PLAN.md 6.2 rögzíti.
//  - Váz (ez a mérföldkő): a döntéslogika itt, motorfüggetlenül készül
//    el (Decision: előre/oldalazás/ugrás/használat + kívánt nézési
//    irány + bemondás); a kliens egyelőre SetViewAngles + +forward /
//    +moveleft / +moveright / +jump / +use konzolparancsokkal hajtja
//    végre, ugyanúgy, ahogy a célzás és az automatikus tüzelés már
//    működik váz szinten. A CreateMove-ra váltáskor csak a végrehajtó
//    réteg cserélődik, ez a logika marad.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace AccessModNav
{
	struct Vec3
	{
		float x, y, z;
		Vec3() : x( 0.0f ), y( 0.0f ), z( 0.0f ) {}
		Vec3( float px, float py, float pz ) : x( px ), y( py ), z( pz ) {}
	};

	inline float Dist( const Vec3 &a, const Vec3 &b )
	{
		float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
		return std::sqrt( dx * dx + dy * dy + dz * dz );
	}

	inline float Dist2D( const Vec3 &a, const Vec3 &b )
	{
		float dx = a.x - b.x, dy = a.y - b.y;
		return std::sqrt( dx * dx + dy * dy );
	}

	// Útponttípusok: az állapotgép ezek alapján dönt ajtó/lift/létra
	// kezelésről.
	enum WaypointKind
	{
		WP_NORMAL = 0,
		WP_DOOR,    // ajtó: megállás, használat, nyitás megvárása
		WP_LIFT,    // lift: beszállás, használat, mozgás megvárása
		WP_LADDER,  // létra: használat + mászás előre mozgással
		WP_GOAL     // végső cél
	};

	struct Waypoint
	{
		Vec3 pos;   // Source egység (1 egység = 1 hüvelyk)
		int kind;   // WaypointKind
		Waypoint() : kind( WP_NORMAL ) {}
		Waypoint( const Vec3 &p, int k ) : pos( p ), kind( k ) {}
	};

	// --- Node-gráf és A* ---------------------------------------------------

	struct Node
	{
		Vec3 pos;
		int kind; // WaypointKind, ha a node ajtó/lift/létra közelében van
		Node() : kind( WP_NORMAL ) {}
		Node( const Vec3 &p, int k ) : pos( p ), kind( k ) {}
	};

	struct Edge
	{
		int to;
		float cost; // Source egységben mért távolság + típusfelár
		Edge() : to( -1 ), cost( 0.0f ) {}
		Edge( int t, float c ) : to( t ), cost( c ) {}
	};

	class Graph
	{
	public:
		int AddNode( const Vec3 &pos, int kind = WP_NORMAL )
		{
			m_nodes.push_back( Node( pos, kind ) );
			m_edges.push_back( std::vector<Edge>() );
			return (int)m_nodes.size() - 1;
		}

		// Irányított él; kétirányú kapcsolathoz AddLink().
		void AddEdge( int from, int to, float cost )
		{
			if ( from < 0 || to < 0 || from >= (int)m_nodes.size() ||
				to >= (int)m_nodes.size() || from == to )
				return;
			if ( cost <= 0.0f )
				cost = Dist( m_nodes[(size_t)from].pos, m_nodes[(size_t)to].pos );
			m_edges[(size_t)from].push_back( Edge( to, cost ) );
		}

		void AddLink( int a, int b, float cost = 0.0f )
		{
			AddEdge( a, b, cost );
			AddEdge( b, a, cost );
		}

		int NodeCount() const { return (int)m_nodes.size(); }
		const Node &GetNode( int i ) const { return m_nodes[(size_t)i]; }
		const std::vector<Edge> &EdgesFrom( int i ) const { return m_edges[(size_t)i]; }

		int NearestNode( const Vec3 &pos ) const
		{
			int best = -1;
			float bestDist = 0.0f;
			for ( size_t i = 0; i < m_nodes.size(); ++i )
			{
				float d = Dist( pos, m_nodes[i].pos );
				if ( best < 0 || d < bestDist )
				{
					best = (int)i;
					bestDist = d;
				}
			}
			return best;
		}

	private:
		std::vector<Node> m_nodes;
		std::vector<std::vector<Edge> > m_edges;
	};

	struct PathResult
	{
		bool found;
		std::vector<int> nodeIds;
		std::vector<Waypoint> waypoints; // kezdő- és célponttal együtt
		float totalCost;
		PathResult() : found( false ), totalCost( 0.0f ) {}
	};

	// A* keresés két node között. blockedNodes: kizárt node-ok
	// (elakadás utáni újratervezéshez). A heurisztika a légvonal-
	// távolság, ezért a költségnek legalább a távolságot kell
	// tartalmaznia (a típusfelár ezt csak növeli, elfogadható marad).
	inline PathResult FindPath( const Graph &graph, int startNode,
		int goalNode, const std::vector<int> &blockedNodes,
		const std::vector<std::pair<int, int> > &blockedEdges =
			std::vector<std::pair<int, int> >() )
	{
		PathResult result;
		int n = graph.NodeCount();
		if ( startNode < 0 || goalNode < 0 || startNode >= n || goalNode >= n )
			return result;
		std::vector<char> blocked( (size_t)n, 0 );
		for ( size_t i = 0; i < blockedNodes.size(); ++i )
			if ( blockedNodes[i] >= 0 && blockedNodes[i] < n &&
				blockedNodes[i] != startNode && blockedNodes[i] != goalNode )
				blocked[(size_t)blockedNodes[i]] = 1;

		const float INF = 1e30f;
		std::vector<float> gScore( (size_t)n, INF );
		std::vector<int> cameFrom( (size_t)n, -1 );
		std::vector<char> closed( (size_t)n, 0 );
		gScore[(size_t)startNode] = 0.0f;
		Vec3 goalPos = graph.GetNode( goalNode ).pos;

		// Egyszerű nyitott lista (node-gráf méretéhez elég; a HL2
		// pályák node-száma ezres nagyságrendű, ez még így is gyors).
		std::vector<int> open;
		open.push_back( startNode );
		while ( !open.empty() )
		{
			int bestIdx = 0;
			float bestF = INF;
			for ( size_t i = 0; i < open.size(); ++i )
			{
				int id = open[i];
				float f = gScore[(size_t)id] + Dist( graph.GetNode( id ).pos, goalPos );
				if ( f < bestF )
				{
					bestF = f;
					bestIdx = (int)i;
				}
			}
			int current = open[(size_t)bestIdx];
			open.erase( open.begin() + bestIdx );
			if ( current == goalNode )
				break;
			if ( closed[(size_t)current] )
				continue;
			closed[(size_t)current] = 1;
			const std::vector<Edge> &edges = graph.EdgesFrom( current );
			for ( size_t i = 0; i < edges.size(); ++i )
			{
				int to = edges[i].to;
				if ( blocked[(size_t)to] || closed[(size_t)to] )
					continue;
				// Kizárt élek (0.12.0): a szerver hull-trace-szel
				// ellenőrzi a kész útvonal szakaszait; a játékos
				// testével járhatatlan AI-linket (forgókapu, zárt
				// ajtó, kerítés) kizárva újratervez, nem ugyanazt
				// a járhatatlan utat adja vissza.
				bool edgeBlocked = false;
				for ( size_t b = 0; b < blockedEdges.size(); ++b )
					if ( blockedEdges[b].first == current &&
						blockedEdges[b].second == to )
					{ edgeBlocked = true; break; }
				if ( edgeBlocked )
					continue;
				float tentative = gScore[(size_t)current] + edges[i].cost;
				if ( tentative < gScore[(size_t)to] )
				{
					gScore[(size_t)to] = tentative;
					cameFrom[(size_t)to] = current;
					open.push_back( to );
				}
			}
		}

		if ( gScore[(size_t)goalNode] >= INF )
			return result;
		std::vector<int> reversed;
		for ( int at = goalNode; at >= 0; at = cameFrom[(size_t)at] )
		{
			reversed.push_back( at );
			if ( at == startNode )
				break;
		}
		if ( reversed.empty() || reversed.back() != startNode )
			return result;
		result.found = true;
		result.totalCost = gScore[(size_t)goalNode];
		for ( size_t i = reversed.size(); i-- > 0; )
		{
			int id = reversed[i];
			result.nodeIds.push_back( id );
			result.waypoints.push_back(
				Waypoint( graph.GetNode( id ).pos, graph.GetNode( id ).kind ) );
		}
		if ( !result.waypoints.empty() )
			result.waypoints.back().kind = WP_GOAL;
		return result;
	}

	// Útvonal két tetszőleges pont között: legközelebbi node-okon át,
	// a pontos kezdő- és célponttal kiegészítve.
	inline PathResult FindPathBetweenPoints( const Graph &graph,
		const Vec3 &start, const Vec3 &goal,
		const std::vector<int> &blockedNodes = std::vector<int>() )
	{
		PathResult result;
		if ( graph.NodeCount() == 0 )
		{
			// Gráf nélkül egyenes vonalú "beacon" vezetés a tartalék:
			// az elakadás-kezelés ilyenkor különösen fontos.
			result.found = true;
			result.waypoints.push_back( Waypoint( goal, WP_GOAL ) );
			result.totalCost = Dist( start, goal );
			return result;
		}
		int startNode = graph.NearestNode( start );
		int goalNode = graph.NearestNode( goal );
		result = FindPath( graph, startNode, goalNode, blockedNodes );
		if ( !result.found )
			return result;
		// Pontos célpont a végére (a node csak közelítés).
		if ( Dist( result.waypoints.back().pos, goal ) > 1.0f )
			result.waypoints.push_back( Waypoint( goal, WP_GOAL ) );
		else
			result.waypoints.back().pos = goal;
		return result;
	}

	// Tartalék waypoint-gráf pontokból (küldetéslépések target_pos
	// pontjai, ajtó-/használható entitások, diagnosztikai napló
	// pozíciói): minden pont összekötődik a hatótávolságon belüli
	// szomszédaival; a lánc (egymást követő lépéspontok) mindig
	// összekötődik, hogy a lépéssorrend útvonalként is járható legyen.
	// Ajtó/lift/létra node-ok felárat kapnak, hogy az A* kerülje őket,
	// ha van egyszerűbb út.
	inline Graph BuildGraphFromPoints( const std::vector<Waypoint> &points,
		float maxEdgeDistUnits )
	{
		Graph graph;
		for ( size_t i = 0; i < points.size(); ++i )
			graph.AddNode( points[i].pos, points[i].kind );
		for ( size_t i = 0; i < points.size(); ++i )
		{
			for ( size_t j = i + 1; j < points.size(); ++j )
			{
				float d = Dist( points[i].pos, points[j].pos );
				bool chain = ( j == i + 1 );
				if ( !chain && d > maxEdgeDistUnits )
					continue;
				float cost = d;
				if ( points[i].kind == WP_DOOR || points[j].kind == WP_DOOR )
					cost += 100.0f;
				if ( points[i].kind == WP_LIFT || points[j].kind == WP_LIFT ||
					points[i].kind == WP_LADDER ||
					points[j].kind == WP_LADDER )
					cost += 300.0f;
				graph.AddLink( (int)i, (int)j, cost );
			}
		}
		return graph;
	}

	// .ain fejléc diagnosztikai ellenőrzése. A formátum nincs
	// dokumentálva és verziófüggő, ezért csak a hihetőséget nézzük:
	// az első két little-endian int32 a fájlverzió és a pályaverzió
	// szokott lenni. Node-okat ebből nem fejtünk vissza; az éles
	// olvasás a motor betöltött AI node-graphjából történik.
	struct AinInfo
	{
		bool plausible;
		int fileVersion;
		int mapVersion;
		AinInfo() : plausible( false ), fileVersion( 0 ), mapVersion( 0 ) {}
	};

	inline AinInfo ParseAinHeader( const unsigned char *data, size_t size )
	{
		AinInfo info;
		if ( !data || size < 8 )
			return info;
		int v0 = (int)( data[0] | ( data[1] << 8 ) | ( data[2] << 16 ) |
			( (unsigned int)data[3] << 24 ) );
		int v1 = (int)( data[4] | ( data[5] << 8 ) | ( data[6] << 16 ) |
			( (unsigned int)data[7] << 24 ) );
		info.fileVersion = v0;
		info.mapVersion = v1;
		// Az ismert .ain verziók kicsi pozitív számok (pl. 37 körüli).
		info.plausible = ( v0 > 0 && v0 < 1000 && v1 >= 0 );
		return info;
	}

	// --- Mozgásvezérlő állapotgép ------------------------------------------

	enum State
	{
		STATE_IDLE = 0,
		STATE_PLANNING,      // útvonalra vár a szervertől
		STATE_MOVING,        // haladás a következő útpont felé
		STATE_DOOR,          // ajtó előtt: használat + nyitás várása
		STATE_LIFT,          // liftben: használat + mozgás várása
		STATE_LADDER,        // létrán: használat + mászás
		STATE_RECOVER_STOP,  // elakadás: megállás
		STATE_RECOVER_STRAFE,// elakadás: oldalazás
		STATE_RECOVER_JUMP,  // elakadás: ugrás előre
		STATE_RECOVER_BACK,  // elakadás: hátralépés akadálytól (0.9.9)
		STATE_PAUSED_SCENE,  // jelenet alatt szünet
		STATE_ARRIVED,
		STATE_FAILED
	};

	struct Decision
	{
		bool forward;
		bool backward;       // hátralépés elakadáskor (0.9.9)
		bool strafeLeft;
		bool strafeRight;
		bool jump;
		bool walk;           // lassu haladas (cel/utpont kozeleben)
		bool use;            // egyszeri használat-impulzus ebben a képkockában
		bool hasDesiredYaw;
		float desiredYawDeg; // kívánt nézési irány (Source yaw, fok)
		bool requestReplan;  // új útvonal kérése a szervertől
		bool requestStraightLine; // tervezési időtúllépés: egyenes vonalú tartalék
		std::string messageHu; // bemondandó szöveg, ha nem üres
		int state;           // State
		Decision()
			: forward( false ), backward( false ), strafeLeft( false ), strafeRight( false ),
			  jump( false ), walk( false ), use( false ), hasDesiredYaw( false ),
			  desiredYawDeg( 0.0f ), requestReplan( false ),
			  requestStraightLine( false ),
			  state( STATE_IDLE ) {}
	};

	inline float AngleDiffDeg( float target, float current )
	{
		float d = target - current;
		while ( d > 180.0f ) d -= 360.0f;
		while ( d < -180.0f ) d += 360.0f;
		return d;
	}

	inline float YawToDeg( const Vec3 &from, const Vec3 &to )
	{
		return std::atan2( to.y - from.y, to.x - from.x ) *
			180.0f / 3.14159265f;
	}

	// Odavezetés-vezérlő. A kliens képkockánként Update()-et hív a
	// játékos pozíciójával és nézési irányával; a visszaadott
	// Decision alapján hajtja végre a mozgást és a bemondást.
	// unitsPerMeter: Source egység méterenként (kb. 39,37).
	class Controller
	{
	public:
		Controller()
			: m_state( STATE_IDLE ), m_resumeState( STATE_MOVING ),
			  m_waypointIndex( 0 ),
			  m_stateSince( 0.0 ), m_anchorTime( 0.0 ),
			  m_recoveries( 0 ), m_replans( 0 ), m_goalRadiusMeters( 1.4f ),
			  m_strafeRight( true ),
			  m_useSent( false ), m_planningFallbackSent( false ), m_lastProgressAnnounce( -1000.0 ),
			  m_progressInterval( 15.0 ), m_unitsPerMeter( 39.37f ),
			  m_bestRemainingMeters( 1e9f ), m_bestRemainingTime( 0.0 ),
			  m_wanderReplans( 0 ), m_totalReplans( 0 ) {}

		int GetState() const { return m_state; }
		bool IsActive() const
		{
			return m_state != STATE_IDLE && m_state != STATE_ARRIVED &&
				m_state != STATE_FAILED;
		}
		const std::string &GoalName() const { return m_goalName; }
		const Vec3 &GoalPos() const { return m_goalPos; }
		size_t WaypointCount() const { return m_path.size(); }
		size_t WaypointIndex() const { return m_waypointIndex; }
		// Aktuális útpont (újra tervezéskor kizárandó pontként is).
		bool CurrentWaypoint( Vec3 &out ) const
		{
			if ( m_waypointIndex >= m_path.size() )
				return false;
			out = m_path[m_waypointIndex].pos;
			return true;
		}

		void Configure( double progressIntervalSeconds )
		{
			m_progressInterval = progressIntervalSeconds;
		}

		// Odavezetés indítása útvonaltervezéssel: a kliens kérje meg a
		// szervertől az útvonalat, majd SetPath()-szal adja át.
		void SetGoalRadiusMeters( float meters )
		{
			m_goalRadiusMeters = meters > 0.3f ? meters : 0.3f;
		}

		std::string BeginPlanning( const Vec3 &goalPos,
			const std::string &goalNameHu, double now,
			const Vec3 *playerPos = NULL, bool quiet = false )
		{
			m_goalPos = goalPos;
			m_goalName = goalNameHu;
			m_path.clear();
			m_waypointIndex = 0;
			m_recoveries = 0;
			if ( !quiet )
			{
				m_replans = 0;
				m_totalReplans = 0;
			}
			m_bestRemainingMeters = 1e9f;
			m_bestRemainingTime = now;
			m_wanderReplans = 0;
			m_state = STATE_PLANNING;
			m_stateSince = now;
			m_planningFallbackSent = false;
			if ( quiet )
				return "";
			char buf[512];
			if ( playerPos )
			{
				float meters = Dist( *playerPos, goalPos ) / m_unitsPerMeter;
				snprintf( buf, sizeof( buf ),
					"Odavezetés indul: %s, légvonalban körülbelül %d méter. "
					"Útvonal tervezése.",
					goalNameHu.c_str(),
					(int)std::floor( meters + 0.5f ) );
				return buf;
			}
			return "Odavezetés indul: " + goalNameHu +
				". Útvonal tervezése.";
		}

		// Szervertől kapott útvonal átadása. Üres útvonal = nincs út.
		std::string SetPath( const std::vector<Waypoint> &path, double now,
			const Vec3 &playerPos, bool quiet = false )
		{
			if ( path.empty() )
			{
				m_state = STATE_FAILED;
				return "Nem találtam járható útvonalat a célhoz: " +
					m_goalName +
					". Próbáld meg kézzel közelebb menni, majd újra kérni az odavezetést.";
			}
			m_path = path;
			m_lastProgressAnnounce = now;
			m_waypointIndex = 0;
			m_state = STATE_MOVING;
			m_stateSince = now;
			ResetAnchor( now, playerPos );
			m_bestRemainingMeters = RemainingMeters( playerPos );
			m_bestRemainingTime = now;
			char buf[512];
			float meters = RemainingMeters( playerPos );
			if ( quiet )
			{
				snprintf( buf, sizeof( buf ),
					"Új útvonal kész, még körülbelül %d méter: %s.",
					(int)std::floor( meters + 0.5f ), m_goalName.c_str() );
				return buf;
			}
			snprintf( buf, sizeof( buf ),
				"Útvonal kész, %d útpont, körülbelül %d méter. Indulás: %s.",
				(int)m_path.size(), (int)std::floor( meters + 0.5f ),
				m_goalName.c_str() );
			return buf;
		}

		std::string Stop( bool userRequested )
		{
			bool wasActive = IsActive();
			m_state = STATE_IDLE;
			m_path.clear();
			m_waypointIndex = 0;
			if ( !wasActive )
				return "";
			return userRequested
				? "Odavezetés leállítva."
				: "Odavezetés megszakítva.";
		}

		void Reset()
		{
			m_state = STATE_IDLE;
			m_path.clear();
			m_waypointIndex = 0;
			m_recoveries = 0;
		}

		float RemainingMeters( const Vec3 &playerPos ) const
		{
			if ( m_path.empty() || m_waypointIndex >= m_path.size() )
				return Dist( playerPos, m_goalPos ) / m_unitsPerMeter;
			float total = Dist( playerPos, m_path[m_waypointIndex].pos );
			for ( size_t i = m_waypointIndex + 1; i < m_path.size(); ++i )
				total += Dist( m_path[i - 1].pos, m_path[i].pos );
			return total / m_unitsPerMeter;
		}

		Decision Update( double now, const Vec3 &playerPos,
			float playerYawDeg, bool scenePaused )
		{
			Decision d;
			d.state = m_state;
			if ( !IsActive() )
				return d;
			if ( m_state == STATE_PLANNING )
			{
				// Tervezési időtúllépés: ha az útvonal 3 mp-en belül
				// nem érkezik meg a szervertől, nem várunk csendben:
				// egyenes vonalú tartalék vezetést kérünk a klienstől,
				// bemondással (0.9.3).
				if ( now - m_stateSince >= 3.0 &&
					!m_planningFallbackSent )
				{
					m_planningFallbackSent = true;
					d.requestStraightLine = true;
					d.messageHu =
						"Az útvonal nem érkezett meg időben, egyenes "
						"vonalban próbálok vezetni a célhoz. "
						"Elakadáskor jelezni fogok.";
				}
				return d;
			}

			// Jelenet alatt szünet: megállunk, bemondjuk, a jelenet
			// végén folytatjuk. (A jelenetjelzés már szünetelteti a
			// lépésváltást is; itt a mozgás áll meg.)
			if ( scenePaused && m_state != STATE_PAUSED_SCENE )
			{
				m_resumeState = m_state;
				m_state = STATE_PAUSED_SCENE;
				m_stateSince = now;
				d.state = m_state;
				d.messageHu =
					"Jelenet kezdődött, az odavezetés szünetel. Hallgasd végig a jelenetet.";
				return d;
			}
			if ( !scenePaused && m_state == STATE_PAUSED_SCENE )
			{
				m_state = ( m_resumeState == STATE_PAUSED_SCENE )
					? STATE_MOVING : m_resumeState;
				m_stateSince = now;
				ResetAnchor( now, playerPos );
				d.state = m_state;
				d.messageHu = "Jelenet vége, az odavezetés folytatódik.";
				// Folytatjuk a normál feldolgozást ebben a képkockában.
			}
			if ( m_state == STATE_PAUSED_SCENE )
				return d;

			if ( m_waypointIndex >= m_path.size() )
			{
				m_state = STATE_ARRIVED;
				d.state = m_state;
				d.messageHu = "Megérkeztél: " + m_goalName + ".";
				return d;
			}
			const Waypoint &wp = m_path[m_waypointIndex];
			float dist2d = Dist2D( playerPos, wp.pos );
			float reachRadius = ( wp.kind == WP_GOAL )
				? m_goalRadiusMeters * m_unitsPerMeter
				: 0.9f * m_unitsPerMeter;

			// Állapotfüggő várakozások (ajtó/lift/létra).
			if ( m_state == STATE_DOOR || m_state == STATE_LIFT ||
				m_state == STATE_LADDER )
			{
				double wait = ( m_state == STATE_LIFT ) ? 4.0
					: ( m_state == STATE_LADDER ) ? 3.0 : 1.2;
				if ( !m_useSent )
				{
					d.use = true;
					m_useSent = true;
				}
				d.hasDesiredYaw = true;
				d.desiredYawDeg = YawToDeg( playerPos, wp.pos );
				if ( m_state == STATE_LADDER )
					d.forward = true; // mászás előre mozgással
				if ( now - m_stateSince >= wait )
				{
					AdvanceWaypoint( now, playerPos );
					if ( m_state == STATE_ARRIVED )
					{
						d.state = m_state;
						d.messageHu = "Megérkeztél: " + m_goalName + ".";
					}
				}
				d.state = m_state;
				return d;
			}

			// Elakadás-helyreállítás lépcsői.
			if ( m_state == STATE_RECOVER_STOP ||
				m_state == STATE_RECOVER_BACK ||
				m_state == STATE_RECOVER_STRAFE ||
				m_state == STATE_RECOVER_JUMP )
			{
				double elapsed = now - m_stateSince;
				if ( m_state == STATE_RECOVER_STOP )
				{
					if ( elapsed < 0.1 )
						d.use = true; // hatha ajto all elottunk
					if ( elapsed >= 0.5 )
						EnterState( STATE_RECOVER_BACK, now );
				}
				else if ( m_state == STATE_RECOVER_BACK )
				{
					// Hátralépés az akadálytól, hogy az oldalazás
					// ne fal mentén csússzon (0.9.9).
					d.backward = true;
					if ( m_strafeRight ) d.strafeRight = true;
					else d.strafeLeft = true;
					if ( elapsed >= 0.45 )
						EnterState( STATE_RECOVER_STRAFE, now );
				}
				else if ( m_state == STATE_RECOVER_STRAFE )
				{
					if ( m_strafeRight ) d.strafeRight = true;
					else d.strafeLeft = true;
					d.forward = true;
					if ( elapsed >= 0.7 )
						EnterState( STATE_RECOVER_JUMP, now );
				}
				else
				{
					d.forward = true;
					d.jump = elapsed < 0.15;
					if ( elapsed >= 0.6 )
					{
						EnterState( STATE_MOVING, now );
						ResetAnchor( now, playerPos );
					}
				}
				d.hasDesiredYaw = true;
				d.desiredYawDeg = YawToDeg( playerPos, wp.pos );
				d.state = m_state;
				return d;
			}

			// Elhaladtunk az útpont mellett: ha a következő útpont
			// már közelebb van, mint az aktuális, és az aktuális
			// 2,5 méteren belül van, nem fordulunk vissza érte
			// (körbejárás szűk helyen, pl. vonatajtó/forgókapu).
			if ( wp.kind == WP_NORMAL &&
				m_waypointIndex + 1 < m_path.size() &&
				dist2d <= 2.5f * m_unitsPerMeter &&
				( Dist2D( playerPos, m_path[m_waypointIndex + 1].pos ) <
					dist2d ||
				  // Elhaladtunk mellette: a játékos már a következő
				  // szakasz irányában van az útponton túl, ne
				  // forduljunk vissza érte (0.12.0).
				  ( ( playerPos.x - wp.pos.x ) *
					( m_path[m_waypointIndex + 1].pos.x - wp.pos.x ) +
				    ( playerPos.y - wp.pos.y ) *
					( m_path[m_waypointIndex + 1].pos.y - wp.pos.y ) > 0.0f &&
				    dist2d <= 1.6f * m_unitsPerMeter ) ) )
			{
				AdvanceWaypoint( now, playerPos );
				d.state = m_state;
				return d;
			}

			// Normál haladás.
			if ( dist2d <= reachRadius &&
				std::fabs( playerPos.z - wp.pos.z ) <= 2.0f * m_unitsPerMeter )
			{
				if ( wp.kind == WP_DOOR || wp.kind == WP_LIFT ||
					wp.kind == WP_LADDER )
				{
					m_useSent = false;
					EnterState( wp.kind == WP_DOOR ? STATE_DOOR
						: wp.kind == WP_LIFT ? STATE_LIFT : STATE_LADDER,
						now );
					d.state = m_state;
					d.messageHu = wp.kind == WP_DOOR
						? "Ajtó előtt állsz, megpróbálom kinyitni."
						: wp.kind == WP_LIFT
							? "Lift. Beszállás és várakozás a mozgásra."
							: "Létra. Mászás indul, előre mozgással.";
					return d;
				}
				AdvanceWaypoint( now, playerPos );
				if ( m_state == STATE_ARRIVED )
				{
					d.state = m_state;
					d.messageHu = "Megérkeztél: " + m_goalName + ".";
					return d;
				}
				d.state = m_state;
				return d;
			}

			float desiredYaw = YawToDeg( playerPos, wp.pos );
			float yawErr = AngleDiffDeg( desiredYaw, playerYawDeg );
			d.hasDesiredYaw = true;
			d.desiredYawDeg = desiredYaw;
			// 0.12.0: nincs oldalazó korrekció haladás közben.
			// Az átlós előre+oldalazás teljes sebességgel fal
			// mentén csúsztatta a karaktert, és az útpont körül
			// keringett (vasútállomás-bolyongás). Helyette:
			// előbb fordulunk a célra, csak utána indulunk;
			// kanyarban és útpont közelében lassan (walk).
			d.forward = std::fabs( yawErr ) < 35.0f;
			d.walk = d.forward &&
				( dist2d < 4.0f * m_unitsPerMeter ||
				  std::fabs( yawErr ) > 12.0f );

			// Bolyongás-észlelés (0.9.9): mozgunk, de a hátralévő
			// távolság 7 másodperce nem csökken érdemben, vagy
			// 3 méterrel nőtt a legjobb értékhez képest. Ilyenkor
			// bemondással újratervezést kérünk ahelyett, hogy a
			// karakter körbe-körbe járna akadályok között.
			{
				float remaining = RemainingMeters( playerPos );
				if ( remaining < m_bestRemainingMeters - 0.5f )
				{
					m_bestRemainingMeters = remaining;
					m_bestRemainingTime = now;
				}
				else if ( now - m_bestRemainingTime >= 5.0 &&
					( remaining > m_bestRemainingMeters + 1.0f ||
					  now - m_bestRemainingTime >= 9.0 ) )
				{
					m_bestRemainingMeters = remaining;
					m_bestRemainingTime = now;
					++m_wanderReplans;
					++m_totalReplans;
					d.forward = false;
					d.strafeLeft = d.strafeRight = false;
					d.state = m_state;
					if ( m_wanderReplans > 3 || m_totalReplans > 10 )
					{
						m_state = STATE_FAILED;
						d.state = m_state;
						d.messageHu =
							"Bolyongást észleltem: a távolság a céltól "
							"nem csökken. Az odavezetés leállt, hogy ne "
							"járj körbe. Cél: " + m_goalName +
							". Nyomd meg az O billentyűt az akadályokhoz, "
							"a V billentyűt a környezethez, vagy a G "
							"billentyűt az új odavezetéshez.";
						return d;
					}
					d.requestReplan = true;
					d.messageHu =
						"Bolyongást észleltem: nem közeledünk a célhoz, "
						"ezért új útvonalat tervezek. Még körülbelül " +
						std::to_string( (int)std::floor( remaining + 0.5f ) ) +
						" méter van hátra.";
					return d;
				}
			}

			// Elakadásészlelés: ha 2,5 másodperc alatt alig mozdultunk
			// az anchorponthoz képest, helyreállítás indul. Három
			// sikertelen helyreállítás után újratervezést kérünk.
			if ( Dist2D( playerPos, m_anchorPos ) > 0.8f * m_unitsPerMeter )
			{
				ResetAnchor( now, playerPos );
				m_recoveries = 0;
			}
			else if ( now - m_anchorTime >= 1.6 &&
				Dist2D( playerPos, m_anchorPos ) <
					0.35f * m_unitsPerMeter )
			{
				++m_recoveries;
				m_strafeRight = !m_strafeRight;
				EnterState( STATE_RECOVER_STOP, now );
				ResetAnchor( now, playerPos );
				d.forward = false;
				d.strafeLeft = d.strafeRight = false;
				d.state = m_state;
				if ( m_recoveries >= 3 )
				{
					m_recoveries = 0;
					++m_replans;
					++m_totalReplans;
					if ( m_replans > 3 || m_totalReplans > 10 )
					{
						m_state = STATE_FAILED;
						d.state = m_state;
						d.messageHu =
							"Nem tudok továbbjutni a célhoz: " + m_goalName +
							". Az odavezetés leállt. Próbáld meg kézzel "
							"közelebb menni, vagy kérd újra az odavezetést a "
							"G billentyűvel.";
						return d;
					}
					d.requestReplan = true;
					d.messageHu =
						"Elakadtam, új útvonalat tervezek a célhoz.";
				}
				else
				{
					d.messageHu =
						"Elakadtam valamiben, megpróbálok oldalazva és ugorva továbbjutni.";
				}
				return d;
			}

			// Időszakos haladásbemondás (ismétlésvédelemmel: csak
			// beállított időközönként, alapból 15 másodpercenként).
			if ( m_progressInterval > 0.0 &&
				now - m_lastProgressAnnounce >= m_progressInterval )
			{
				m_lastProgressAnnounce = now;
				char buf[256];
				snprintf( buf, sizeof( buf ),
					"Odavezetés folyamatban: még körülbelül %d méter a célig, "
					"%d. útpont a %d-ból.",
					(int)std::floor( RemainingMeters( playerPos ) + 0.5f ),
					(int)m_waypointIndex + 1, (int)m_path.size() );
				d.messageHu = buf;
			}
			d.state = m_state;
			return d;
		}

	private:
		void EnterState( int state, double now )
		{
			m_state = state;
			m_stateSince = now;
		}

		void ResetAnchor( double now, const Vec3 &pos )
		{
			m_anchorTime = now;
			m_anchorPos = pos;
		}

		void AdvanceWaypoint( double now, const Vec3 &playerPos )
		{
			++m_waypointIndex;
			// Útpont elérése valódi haladás: a bolyongás-számláló
			// nullázódik, különben a pálya eleji újratervezések
			// után később is azonnal leállna a vezetés.
			m_wanderReplans = 0;
			m_bestRemainingMeters = 1e9f;
			m_bestRemainingTime = now;
			m_recoveries = 0;
			m_replans = 0;
			ResetAnchor( now, playerPos );
			if ( m_waypointIndex >= m_path.size() )
				m_state = STATE_ARRIVED;
			else
				EnterState( STATE_MOVING, now );
		}

		int m_state;
		int m_resumeState;
		std::vector<Waypoint> m_path;
		size_t m_waypointIndex;
		Vec3 m_goalPos;
		std::string m_goalName;
		double m_stateSince;
		double m_anchorTime;
		Vec3 m_anchorPos;
		int m_recoveries;
		int m_replans;
		float m_goalRadiusMeters;
		bool m_strafeRight;
		bool m_useSent;
		bool m_planningFallbackSent;
		double m_lastProgressAnnounce;
		double m_progressInterval;
		float m_unitsPerMeter;
		float m_bestRemainingMeters;
		double m_bestRemainingTime;
		int m_wanderReplans;
		int m_totalReplans; // célonkénti összes újratervezés (0.10.1)
	};
}
