#include "cbase.h"
#include "accessmod_server.h"
#include "entity_dump.h"
#include "../shared/accessmod_log.h"
#include "entitylist.h"
#include "player.h"
#include "enginecallback.h"
#include "recipientfilter.h"
#include "util.h"
#include "basecombatcharacter.h"
#include "ai_basenpc.h"
#include "../shared/targeting.h"
#include "../shared/scanner.h"
#include "../shared/navigation.h"
#include "../shared/version.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <vector>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static bool s_initialized = false;
static std::string s_gameDir;

void AccessMod_DumpEntities()
{
	std::string path = s_gameDir;
	if ( !path.empty() && path[path.size() - 1] != '\\' && path[path.size() - 1] != '/' )
		path += "\\";
	path += "accessmod_entities.log";

	std::ofstream out( path.c_str(), std::ios::app );
	if ( !out )
	{
		Warning( "[AccessMod] Nem irhato a naplofajl: %s\n", path.c_str() );
		return;
	}

	out << "\n==== Entitaslista, palya: " << gpGlobals->mapname.ToCStr() << " ====\n";
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( pPlayer )
	{
		Vector o = pPlayer->GetAbsOrigin();
		out << "JATEKOS pozicio: " << o.x << " " << o.y << " " << o.z
			<< " egeszseg: " << pPlayer->GetHealth() << "\n";
	}

	int count = 0;
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL; pEnt = gEntList.NextEnt( pEnt ) )
	{
		Vector o = pEnt->GetAbsOrigin();
		out << pEnt->GetClassname()
			<< " nev=\"" << pEnt->GetEntityName().ToCStr() << "\""
			<< " pozicio=" << o.x << " " << o.y << " " << o.z
			<< " egeszseg=" << pEnt->GetHealth()
			<< "\n";
		++count;
	}
	out << "==== Osszesen " << count << " entitas ====\n";
	Msg( "[AccessMod] %d entitas naplozva ide: %s\n", count, path.c_str() );
	AccessModLog::Write( "Entitasnaplo kesz: %d entitas, fajl: %s", count, path.c_str() );
}

static void CC_DumpEntities() { AccessMod_DumpEntities(); }
static ConCommand accessmod_dump_entities( "accessmod_dump_entities", CC_DumpEntities,
	"Entitaslista naplozasa az accessmod_entities.log fajlba", FCVAR_GAMEDLL );

// Célpontjelöltek küldése a kliensnek (AccessModTargets user message).
// A kliens T billentyűje és a rögzített célpont frissítése kéri
// (accessmod_target_scan). Csak ellenséges harci karakterek mennek át
// (barátok, pl. Alyx, Barney, civilek soha), halott ellenség is
// szerepelhet, hogy a kliens az ölést a célpontvesztéstől
// megkülönböztethesse. A prioritásrendezés és bemondás kliensoldalon,
// motorfüggetlen logikával történik (shared/targeting.h).
void AccessMod_SendTargets()
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;

	struct Row
	{
		CBaseCombatCharacter *ent;
		float distMeters;
	};
	std::vector<Row> rows;
	Vector eye = pPlayer->EyePosition();
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		CBaseCombatCharacter *pChar =
			dynamic_cast<CBaseCombatCharacter *>( pEnt );
		if ( !pChar || pChar == pPlayer )
			continue;
		const char *pClass = pChar->GetClassname();
		if ( AccessModTarget::IsFriendlyClass( pClass ) )
			continue;
		Disposition_t disp = pChar->IRelationType( pPlayer );
		bool friendly = ( disp == D_LI );
		bool hostile = ( disp == D_HT ) ||
			AccessModTarget::IsHostileClass( pClass );
		if ( friendly || !hostile )
			continue;
		float distMeters = eye.DistTo( pChar->WorldSpaceCenter() ) / 39.37f;
		if ( distMeters > 80.0f )
			continue;
		Row row;
		row.ent = pChar;
		row.distMeters = distMeters;
		rows.push_back( row );
	}
	std::sort( rows.begin(), rows.end(),
		[]( const Row &a, const Row &b ) { return a.distMeters < b.distMeters; } );
	if ( rows.size() > 32 )
		rows.resize( 32 );

	QAngle eyeAngles = pPlayer->EyeAngles();
	CSingleUserRecipientFilter filter( pPlayer );
	filter.MakeReliable();
	UserMessageBegin( filter, "AccessModTargets" );
		WRITE_BYTE( (int)rows.size() );
		for ( size_t i = 0; i < rows.size(); ++i )
		{
			CBaseCombatCharacter *pChar = rows[i].ent;
			CAI_BaseNPC *pNpc = dynamic_cast<CAI_BaseNPC *>( pChar );
			bool attacking = pNpc && pNpc->GetEnemy() == pPlayer;
			bool visible = pChar->IsAlive() && pPlayer->FVisible( pChar );
			Vector center = pChar->WorldSpaceCenter();
			Vector delta = center - eye;
			float bearing = atan2f( delta.y, delta.x ) * 180.0f / 3.14159265f
				- eyeAngles.y;
			while ( bearing > 180.0f ) bearing -= 360.0f;
			while ( bearing < -180.0f ) bearing += 360.0f;
			int flags = 1; // hostile
			if ( attacking ) flags |= 4;
			if ( visible ) flags |= 8;
			WRITE_SHORT( pChar->entindex() );
			WRITE_STRING( pChar->GetClassname() );
			WRITE_STRING( pChar->GetEntityName().ToCStr() );
			WRITE_SHORT( pChar->GetHealth() );
			WRITE_SHORT( pChar->GetMaxHealth() );
			WRITE_BYTE( flags );
			WRITE_FLOAT( rows[i].distMeters );
			WRITE_FLOAT( bearing );
			WRITE_FLOAT( center.x );
			WRITE_FLOAT( center.y );
			WRITE_FLOAT( center.z );
		}
	MessageEnd();
}

static void CC_TargetScan() { AccessMod_SendTargets(); }
static ConCommand accessmod_target_scan( "accessmod_target_scan", CC_TargetScan,
	"Celpontjeloltek kuldese a kliensnek (AccessMod celzas)", FCVAR_GAMEDLL );

static void AccessMod_CheckAinFile( const char *pMapName );

void AccessMod_ServerInit()
{
	if ( s_initialized )
		return;
	s_initialized = true;
	// IVEngineServer::GetGameDir pufferbe ir (a kliens GetGameDirectory
	// valtozata itt nincs meg).
	char gameDir[512];
	gameDir[0] = '\0';
	if ( engine )
		engine->GetGameDir( gameDir, (int)sizeof( gameDir ) );
	s_gameDir = gameDir[0] ? gameDir : ".";
	AccessModLog::Init( s_gameDir.c_str(), "accessmod_server.log" );
	AccessModLog::Write( "AccessMod szerver inicializalas. Verzió: %s. Mod mappa: %s",
		AccessModVersion::Current(), s_gameDir.c_str() );
	Msg( "[AccessMod] Szerver oldal betoltve.\n" );
}

void AccessMod_ServerLevelInit( const char *pMapName )
{
	AccessModLog::Write( "Szerver palya betoltese: %s", pMapName ? pMapName : "?" );
	AccessMod_CheckAinFile( pMapName );
}

// Átvezető jelenet eseménye a kliensnek. A hookok a sceneentity.cpp-ben
// vannak (patch): CSceneEntity::StartPlayback, OnSceneFinished és
// DispatchStartSpeak. Itt csak továbbítjuk az adatot; a szűrést és a
// bemondást a kliens végzi a jelenetadatbázis alapján, hogy a
// beállítások (accessmod_scene_*) kliensoldalon élhessenek.
void AccessMod_SceneEvent( int type, const char *pEntityName,
	const char *pSceneFile, const char *pClassName,
	const char *pActorClass, const char *pActorName,
	const char *pSoundName, bool canceled )
{
	AccessModLog::Write( "Jelenetesemeny szerver: tipus=%d osztaly=%s entitas=%s fajl=%s szereplo=%s/%s hang=%s",
		type, pClassName ? pClassName : "", pEntityName ? pEntityName : "",
		pSceneFile ? pSceneFile : "", pActorClass ? pActorClass : "",
		pActorName ? pActorName : "", pSoundName ? pSoundName : "" );

	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;

	CSingleUserRecipientFilter filter( pPlayer );
	filter.MakeReliable();
	UserMessageBegin( filter, "AccessModScene" );
		WRITE_BYTE( type );
		WRITE_STRING( pEntityName ? pEntityName : "" );
		WRITE_STRING( pSceneFile ? pSceneFile : "" );
		WRITE_STRING( pClassName ? pClassName : "" );
		WRITE_STRING( pActorClass ? pActorClass : "" );
		WRITE_STRING( pActorName ? pActorName : "" );
		WRITE_STRING( pSoundName ? pSoundName : "" );
		WRITE_BYTE( canceled ? 1 : 0 );
	MessageEnd();
}

// --- Objektumszkenner és odavezetés-útvonal (szerveroldal) ------------------
// A szkenner pillanatképe a célzás mintáját követi: a kliens kéri
// (accessmod_scan_request), a szerver gyűjti a közeli érdekes
// entitásokat, a kategorizálás/rendezés/bemondás kliensoldalon,
// motorfüggetlen logikával történik (shared/scanner.h).
void AccessMod_SendScan()
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;

	Vector eye = pPlayer->EyePosition();
	QAngle eyeAngles = pPlayer->EyeAngles();
	std::vector<AccessModScan::Object> objects;
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		if ( pEnt == pPlayer )
			continue;
		AccessModScan::Object o;
		o.id = pEnt->entindex();
		o.className = pEnt->GetClassname() ? pEnt->GetClassname() : "";
		o.entityName = pEnt->GetEntityName().ToCStr();
		o.modelName = STRING( pEnt->GetModelName() );
		o.health = pEnt->GetHealth();
		o.maxHealth = pEnt->GetMaxHealth();
		if ( !AccessModScan::IsInteresting( o ) )
			continue;
		// Kézben lévő fegyver/tárgy nem felvehető objektum.
		if ( AccessModScan::IsPickupClass( o.className ) &&
			pEnt->GetOwnerEntity() != NULL )
			continue;
		Vector center = pEnt->WorldSpaceCenter();
		o.distanceMeters = eye.DistTo( center ) / 39.37f;
		if ( o.distanceMeters > 80.0f )
			continue;
		Vector delta = center - eye;
		o.bearingDeg = atan2f( delta.y, delta.x ) * 180.0f / 3.14159265f
			- eyeAngles.y;
		while ( o.bearingDeg > 180.0f ) o.bearingDeg -= 360.0f;
		while ( o.bearingDeg < -180.0f ) o.bearingDeg += 360.0f;
		o.heightDiffMeters = delta.z / 39.37f;
		o.visible = pPlayer->FVisible( pEnt );
		o.pos[0] = center.x;
		o.pos[1] = center.y;
		o.pos[2] = center.z;
		CBaseCombatCharacter *pChar =
			dynamic_cast<CBaseCombatCharacter *>( pEnt );
		if ( pChar )
		{
			Disposition_t disp = pChar->IRelationType( pPlayer );
			o.friendly = ( disp == D_LI ) ||
				AccessModTarget::IsFriendlyClass( o.className );
			o.hostile = !o.friendly && ( ( disp == D_HT ) ||
				AccessModTarget::IsHostileClass( o.className ) );
			CAI_BaseNPC *pNpc = dynamic_cast<CAI_BaseNPC *>( pChar );
			o.attacking = pNpc && pNpc->GetEnemy() == pPlayer;
		}
		objects.push_back( o );
	}
	std::sort( objects.begin(), objects.end(),
		[]( const AccessModScan::Object &a, const AccessModScan::Object &b ) {
			return AccessModScan::SortScore( a ) <
				AccessModScan::SortScore( b );
		} );
	if ( objects.size() > 48 )
		objects.resize( 48 );

	CSingleUserRecipientFilter filter( pPlayer );
	filter.MakeReliable();
	UserMessageBegin( filter, "AccessModScan" );
		WRITE_BYTE( (int)objects.size() );
		for ( size_t i = 0; i < objects.size(); ++i )
		{
			const AccessModScan::Object &o = objects[i];
			int flags = 0;
			if ( o.hostile ) flags |= 1;
			if ( o.friendly ) flags |= 2;
			if ( o.attacking ) flags |= 4;
			if ( o.visible ) flags |= 8;
			WRITE_SHORT( o.id );
			WRITE_STRING( o.className.c_str() );
			WRITE_STRING( o.entityName.c_str() );
			WRITE_STRING( o.modelName.c_str() );
			WRITE_SHORT( o.health );
			WRITE_SHORT( o.maxHealth );
			WRITE_BYTE( flags );
			WRITE_FLOAT( o.distanceMeters );
			WRITE_FLOAT( o.bearingDeg );
			WRITE_FLOAT( o.heightDiffMeters );
			WRITE_FLOAT( o.pos[0] );
			WRITE_FLOAT( o.pos[1] );
			WRITE_FLOAT( o.pos[2] );
		}
	MessageEnd();
	AccessModLog::Write( "Szkenner pillanatkep kuldve: %d objektum",
		(int)objects.size() );
}

static void CC_ScanRequest() { AccessMod_SendScan(); }
static ConCommand accessmod_scan_request( "accessmod_scan_request",
	CC_ScanRequest, "Szkenner pillanatkep kuldese a kliensnek",
	FCVAR_GAMEDLL );

// .ain diagnosztika: a pálya AI node-graph fájlja létezik-e, milyen
// verzió. A fájlt nem parszoljuk (verziófüggő, dokumentálatlan
// formátum); az éles node-olvasás a motor betöltött AI hálózatából
// történne (lásd lent), ez csak naplódiagnosztika a teszthez.
static void AccessMod_CheckAinFile( const char *pMapName )
{
	if ( !pMapName || !pMapName[0] )
		return;
	std::string path = s_gameDir;
	if ( !path.empty() && path[path.size() - 1] != '\\' &&
		path[path.size() - 1] != '/' )
		path += "\\";
	path += "maps\\graphs\\";
	path += pMapName;
	path += ".ain";
	std::ifstream in( path.c_str(), std::ios::binary );
	if ( !in )
	{
		AccessModLog::Write(
			"AIN diagnosztika: nem talalhato (mod mappaban): %s", path.c_str() );
		return;
	}
	unsigned char header[8];
	in.read( (char *)header, sizeof( header ) );
	AccessModNav::AinInfo info = AccessModNav::ParseAinHeader( header,
		(size_t)in.gcount() );
	AccessModLog::Write(
		"AIN diagnosztika: %s hiheto=%d fajlverzio=%d palyaverzio=%d",
		path.c_str(), info.plausible ? 1 : 0, info.fileVersion,
		info.mapVersion );
}

// Útvonaltervezés az odavezetéshez (accessmod_nav_path x y z).
//
// Elsődleges terv (Windows-buildkor igazolandó): a motorba betöltött
// AI node-graph olvasása (ai_network.h: CAI_Network / g_pAINetwork,
// CAI_Node és kapcsolatai), node-onként egy gráfponttal, kapcsolatonként
// éllel, típusfelárral (ugrás/mászás drága, ajtó feláras). A pontos
// SDK API-t a buildnapló alapján kell véglegesíteni, ezért ez a rész
// egyelőre kikapcsolt váz:
//
// #if 0
//   for each CAI_Node in g_pAINetwork: graph.AddNode( node->GetOrigin() )
//   for each link: graph.AddEdge( from, to, cost + typePenalty )
// #endif
//
// Aktív tartalék: waypoint-gráf a pálya entitásaiból — info_node
// pontok (ha a motor nem távolította el őket), ajtók, létrák, liftek
// és használható tárgyak pozíciói, plusz a játékos és a cél. Élek a
// közeli pontok között, látóvonal-ellenőrzéssel (trace), A* kereséssel
// (shared/navigation.h). Ha így sincs út, a kliens egyenes vonalú
// vezetést kap elakadás-kezeléssel, vagy hibaüzenetet.
static bool AccessMod_HasLineOfSight( const Vector &from, const Vector &to,
	CBasePlayer *pPlayer )
{
	trace_t tr;
	UTIL_TraceLine( from, to, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr );
	return tr.fraction >= 0.99f;
}

void AccessMod_SendNavPath( const Vector &goal )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;
	Vector start = pPlayer->GetAbsOrigin();

	struct WaypointEnt
	{
		Vector pos;
		int kind;
		float score;
	};
	std::vector<WaypointEnt> ents;
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		const char *pClass = pEnt->GetClassname();
		if ( !pClass )
			continue;
		std::string cls = pClass;
		int kind = AccessModNav::WP_NORMAL;
		bool isWaypoint =
			AccessModScan::StartsWithStr( cls, "info_node" ) ||
			AccessModScan::IsDoorClass( cls ) ||
			AccessModScan::IsUsableClass( cls );
		if ( AccessModScan::IsDoorClass( cls ) )
			kind = AccessModNav::WP_DOOR;
		else if ( cls == "func_useableladder" || cls == "func_ladder" )
			kind = AccessModNav::WP_LADDER;
		else if ( cls == "func_tracktrain" || cls == "func_movelinear" )
		{
			kind = AccessModNav::WP_LIFT;
			isWaypoint = true;
		}
		if ( !isWaypoint )
			continue;
		WaypointEnt we;
		we.pos = pEnt->WorldSpaceCenter();
		we.kind = kind;
		we.score = start.DistTo( we.pos ) + goal.DistTo( we.pos );
		ents.push_back( we );
	}
	std::sort( ents.begin(), ents.end(),
		[]( const WaypointEnt &a, const WaypointEnt &b ) {
			return a.score < b.score;
		} );
	if ( ents.size() > 120 )
		ents.resize( 120 );

	AccessModNav::Graph graph;
	graph.AddNode( AccessModNav::Vec3( start.x, start.y, start.z ) );
	int goalNode = graph.AddNode(
		AccessModNav::Vec3( goal.x, goal.y, goal.z ),
		AccessModNav::WP_GOAL );
	for ( size_t i = 0; i < ents.size(); ++i )
		graph.AddNode(
			AccessModNav::Vec3( ents[i].pos.x, ents[i].pos.y, ents[i].pos.z ),
			ents[i].kind );

	const float kMaxEdgeUnits = 30.0f * 39.37f; // 30 méter
	for ( int i = 0; i < graph.NodeCount(); ++i )
	{
		for ( int j = i + 1; j < graph.NodeCount(); ++j )
		{
			AccessModNav::Vec3 a = graph.GetNode( i ).pos;
			AccessModNav::Vec3 b = graph.GetNode( j ).pos;
			float dist = AccessModNav::Dist( a, b );
			if ( dist > kMaxEdgeUnits )
				continue;
			// A játékos-cél közvetlen él csak rálátással mehet, különben
			// a waypointok kikerülnék a falakat "átvágva".
			Vector va( a.x, a.y, a.z + 36.0f );
			Vector vb( b.x, b.y, b.z + 36.0f );
			if ( !AccessMod_HasLineOfSight( va, vb, pPlayer ) )
				continue;
			float cost = dist;
			if ( graph.GetNode( i ).kind == AccessModNav::WP_DOOR ||
				graph.GetNode( j ).kind == AccessModNav::WP_DOOR )
				cost += 100.0f;
			if ( graph.GetNode( i ).kind == AccessModNav::WP_LIFT ||
				graph.GetNode( j ).kind == AccessModNav::WP_LIFT ||
				graph.GetNode( i ).kind == AccessModNav::WP_LADDER ||
				graph.GetNode( j ).kind == AccessModNav::WP_LADDER )
				cost += 300.0f;
			graph.AddLink( i, j, cost );
		}
	}

	AccessModNav::PathResult path = AccessModNav::FindPath( graph, 0,
		goalNode, std::vector<int>() );
	std::vector<AccessModNav::Waypoint> waypoints;
	if ( path.found )
	{
		waypoints = path.waypoints;
		// A kezdőpont (játékos) nem kell útpontnak.
		if ( waypoints.size() > 1 )
			waypoints.erase( waypoints.begin() );
		if ( !waypoints.empty() )
		{
			waypoints.back().pos =
				AccessModNav::Vec3( goal.x, goal.y, goal.z );
			waypoints.back().kind = AccessModNav::WP_GOAL;
		}
	}
	// User message méretkorlát: legfeljebb 64 útpont, mintavételezve.
	while ( waypoints.size() > 64 )
	{
		std::vector<AccessModNav::Waypoint> sampled;
		for ( size_t i = 0; i < waypoints.size(); i += 2 )
			sampled.push_back( waypoints[i] );
		if ( sampled.back().kind != AccessModNav::WP_GOAL )
			sampled.push_back( waypoints.back() );
		waypoints = sampled;
	}

	AccessModLog::Write(
		"Odavezetes utvonal: cel=%.0f %.0f %.0f waypoint-entitas=%d node=%d talalt=%d utpont=%d",
		goal.x, goal.y, goal.z, (int)ents.size(), graph.NodeCount(),
		path.found ? 1 : 0, (int)waypoints.size() );

	CSingleUserRecipientFilter filter( pPlayer );
	filter.MakeReliable();
	UserMessageBegin( filter, "AccessModNavPath" );
		WRITE_BYTE( (int)waypoints.size() );
		for ( size_t i = 0; i < waypoints.size(); ++i )
		{
			WRITE_FLOAT( waypoints[i].pos.x );
			WRITE_FLOAT( waypoints[i].pos.y );
			WRITE_FLOAT( waypoints[i].pos.z );
			WRITE_BYTE( waypoints[i].kind );
		}
	MessageEnd();
}

static void CC_NavPath( const CCommand &args )
{
	if ( args.ArgC() < 4 )
	{
		Warning( "[AccessMod] Hasznalat: accessmod_nav_path x y z\n" );
		return;
	}
	Vector goal( (float)atof( args[1] ), (float)atof( args[2] ),
		(float)atof( args[3] ) );
	AccessMod_SendNavPath( goal );
}
static ConCommand accessmod_nav_path( "accessmod_nav_path", CC_NavPath,
	"Utvonaltervezes az odavezetes celjahoz (x y z), AccessModNavPath uzenet",
	FCVAR_GAMEDLL );
