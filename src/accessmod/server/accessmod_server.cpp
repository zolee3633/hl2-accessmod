#include "cbase.h"
#include "accessmod_server.h"
#include "entity_dump.h"
#include "../shared/accessmod_log.h"
#include "../shared/accessmod_bootstrap.h"
#include "entitylist.h"
#include "player.h"
#include "enginecallback.h"
#include "recipientfilter.h"
#include "util.h"
#include "basecombatcharacter.h"
#include "ai_basenpc.h"
#include "ai_network.h"
#include "ai_node.h"
#include "ai_link.h"
#include "../shared/targeting.h"
#include "../shared/scanner.h"
#include "../shared/navigation.h"
#include "../shared/goal_resolution.h"
#include "../shared/obstacle.h"
#include "../shared/version.h"
#include "../shared/usermsg_chunk.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <vector>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static AccessModBootstrap::Marker s_bootstrapMarker( "server.dll", ACCESSMOD_VERSION );
static bool s_initialized = false;
static std::string s_gameDir;
static int s_scanSeq = 0;
static int s_navSeq = 0;
static int s_targetSeq = 0;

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

static void CC_DumpEntities()
{
	AccessModLog::Write( "Szerver parancs megkapva: accessmod_dump_entities" );
	AccessMod_DumpEntities();
}
static ConCommand accessmod_dump_entities( "accessmod_dump_entities", CC_DumpEntities,
	"Entitaslista naplozasa az accessmod_entities.log fajlba", FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );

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
		CBaseEntity *ent;
		float distMeters;
	};
	std::vector<Row> rows;
	Vector eye = pPlayer->EyePosition();
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		CBaseCombatCharacter *pChar =
			dynamic_cast<CBaseCombatCharacter *>( pEnt );
		const char *pClass = pEnt->GetClassname();
		bool isGrenade = pClass && !strcmp( pClass, "npc_grenade_frag" );
		if ( ( !pChar && !isGrenade ) || pEnt == pPlayer )
			continue;
		if ( AccessModTarget::IsFriendlyClass( pClass ) )
			continue;
		bool friendly = false;
		bool hostile = isGrenade ||
			AccessModTarget::IsHostileClass( pClass );
		if ( pChar )
		{
			Disposition_t disp = pChar->IRelationType( pPlayer );
			friendly = ( disp == D_LI );
			hostile = hostile || ( disp == D_HT );
		}
		if ( friendly || !hostile )
			continue;
		float distMeters = eye.DistTo( pEnt->WorldSpaceCenter() ) / 39.37f;
		if ( distMeters > 80.0f )
			continue;
		Row row;
		row.ent = pEnt;
		row.distMeters = distMeters;
		rows.push_back( row );
	}
	std::sort( rows.begin(), rows.end(),
		[]( const Row &a, const Row &b ) { return a.distMeters < b.distMeters; } );
	if ( rows.size() > 32 )
		rows.resize( 32 );

	QAngle eyeAngles = pPlayer->EyeAngles();
	// 0.9.7: darabolás, mert a user message korlátja 255 bájt;
	// a nagyobb üzenetet a motor csendben eldobta.
	std::vector<int> sizes;
	for ( size_t i = 0; i < rows.size(); ++i )
		sizes.push_back( AccessModUserMsg::TargetRowBytes(
			rows[i].ent->GetClassname() ? rows[i].ent->GetClassname() : "",
			rows[i].ent->GetEntityName().ToCStr() ) );
	std::vector<std::pair<size_t, size_t> > chunks =
		AccessModUserMsg::PlanChunks( sizes, 5 );
	int seq = ++s_targetSeq & 0xFF;
	for ( size_t c = 0; c < chunks.size(); ++c )
	{
		CSingleUserRecipientFilter filter( pPlayer );
		filter.MakeReliable();
		UserMessageBegin( filter, "AccessModTargets" );
			WRITE_BYTE( seq );
			WRITE_BYTE( (int)c );
			WRITE_BYTE( (int)chunks.size() );
			WRITE_BYTE( (int)rows.size() );
			WRITE_BYTE( (int)( chunks[c].second - chunks[c].first ) );
			for ( size_t i = chunks[c].first; i < chunks[c].second; ++i )
			{
				CBaseEntity *pEnt = rows[i].ent;
				CBaseCombatCharacter *pChar = dynamic_cast<CBaseCombatCharacter *>( pEnt );
				CAI_BaseNPC *pNpc = dynamic_cast<CAI_BaseNPC *>( pChar );
				bool attacking = pNpc && pNpc->GetEnemy() == pPlayer;
				bool visible = pPlayer->FVisible( pEnt ) && ( !pChar || pChar->IsAlive() );
				Vector center = pEnt->WorldSpaceCenter();
				Vector delta = center - eye;
				float bearing = eyeAngles.y - atan2f( delta.y, delta.x ) * 180.0f / 3.14159265f;
				while ( bearing > 180.0f ) bearing -= 360.0f;
				while ( bearing < -180.0f ) bearing += 360.0f;
				int flags = 1;
				if ( attacking ) flags |= 4;
				if ( visible ) flags |= 8;
				WRITE_SHORT( pEnt->entindex() );
				WRITE_STRING( AccessModUserMsg::TruncateBytes(
					pEnt->GetClassname() ? pEnt->GetClassname() : "", 31 ).c_str() );
				WRITE_STRING( AccessModUserMsg::TruncateBytes(
					pEnt->GetEntityName().ToCStr(), 31 ).c_str() );
				WRITE_SHORT( pChar ? pChar->GetHealth() : 1 );
				WRITE_SHORT( pChar ? pChar->GetMaxHealth() : 1 );
				WRITE_BYTE( flags );
				WRITE_FLOAT( rows[i].distMeters );
				WRITE_FLOAT( bearing );
				WRITE_FLOAT( center.x );
				WRITE_FLOAT( center.y );
				WRITE_FLOAT( center.z );
			}
		MessageEnd();
	}
	AccessModLog::Write( "Celpont pillanatkep kuldve: %d cel, %d darabban (seq=%d)",
		(int)rows.size(), (int)chunks.size(), seq );
}

static void CC_TargetScan()
{
	AccessModLog::Write( "Szerver parancs megkapva: accessmod_target_scan" );
	AccessMod_SendTargets();
}
static ConCommand accessmod_target_scan( "accessmod_target_scan", CC_TargetScan,
	"Celpontjeloltek kuldese a kliensnek (AccessMod celzas)", FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );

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
		WRITE_STRING( AccessModUserMsg::TruncateBytes( pEntityName ? pEntityName : "", 27 ).c_str() );
		WRITE_STRING( AccessModUserMsg::TruncateBytes( pSceneFile ? pSceneFile : "", 63 ).c_str() );
		WRITE_STRING( AccessModUserMsg::TruncateBytes( pClassName ? pClassName : "", 27 ).c_str() );
		WRITE_STRING( AccessModUserMsg::TruncateBytes( pActorClass ? pActorClass : "", 27 ).c_str() );
		WRITE_STRING( AccessModUserMsg::TruncateBytes( pActorName ? pActorName : "", 27 ).c_str() );
		WRITE_STRING( AccessModUserMsg::TruncateBytes( pSoundName ? pSoundName : "", 27 ).c_str() );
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
	{
		AccessModLog::Write(
			"Szkenner: nincs jatekos, pillanatkep nem kuldheto." );
		return;
	}

	Vector eye = pPlayer->EyePosition();
	QAngle eyeAngles = pPlayer->EyeAngles();
	std::vector<AccessModScan::Object> objects;
	int rawCount = 0;
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		++rawCount;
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
		o.bearingDeg = eyeAngles.y - atan2f( delta.y, delta.x ) * 180.0f / 3.14159265f;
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
	// Akadályokból csak a legközelebbi 12 menjen át, hogy a
	// prop_static tömeg ne szorítsa ki a fontos objektumokat.
	{
		std::vector<AccessModScan::Object> kept;
		int obstacles = 0;
		for ( size_t i = 0; i < objects.size(); ++i )
		{
			if ( AccessModScan::Categorize( objects[i] ) ==
				AccessModScan::CAT_OBSTACLE && ++obstacles > 12 )
				continue;
			kept.push_back( objects[i] );
		}
		objects = kept;
	}
	// Emberek (civilek, rendőrök, Alyx, Barney, Kleiner) és
	// felvehető/használható tárgyak soha ne essenek ki a korlát
	// miatt: előbb őket tartjuk meg, a teljes korlát 96.
	if ( objects.size() > 96 )
	{
		std::vector<AccessModScan::Object> kept;
		for ( size_t i = 0; i < objects.size() && kept.size() < 96; ++i )
			if ( AccessModScan::IsPersonClass( objects[i].className ) )
				kept.push_back( objects[i] );
		for ( size_t i = 0; i < objects.size() && kept.size() < 96; ++i )
			if ( !AccessModScan::IsPersonClass( objects[i].className ) &&
				AccessModScan::Categorize( objects[i] ) !=
					AccessModScan::CAT_OBSTACLE )
				kept.push_back( objects[i] );
		for ( size_t i = 0; i < objects.size() && kept.size() < 96; ++i )
			if ( AccessModScan::Categorize( objects[i] ) ==
				AccessModScan::CAT_OBSTACLE )
				kept.push_back( objects[i] );
		objects = kept;
	}

	// 0.9.7 GYÖKÉROK: a user message korlátja 255 bájt. Az egyben
	// küldött 55-96 objektumos pillanatképet a motor csendben
	// eldobta (270 küldés, 42 kliens-watchdog a felhasználó
	// naplójában). Most darabolva küldjük, sorszámmal, csonkolt
	// stringekkel; a kliens összefűzi és darabonként naplózza.
	std::vector<int> sizes;
	for ( size_t i = 0; i < objects.size(); ++i )
		sizes.push_back( AccessModUserMsg::ScanObjectBytes(
			objects[i].className, objects[i].entityName,
			objects[i].modelName ) );
	std::vector<std::pair<size_t, size_t> > chunks =
		AccessModUserMsg::PlanChunks( sizes, 7 );
	int seq = ++s_scanSeq & 0xFF;
	for ( size_t c = 0; c < chunks.size(); ++c )
	{
		CSingleUserRecipientFilter filter( pPlayer );
		filter.MakeReliable();
		UserMessageBegin( filter, "AccessModScan" );
			WRITE_BYTE( seq );
			WRITE_BYTE( (int)c );
			WRITE_BYTE( (int)chunks.size() );
			WRITE_BYTE( (int)objects.size() );
			WRITE_BYTE( (int)( chunks[c].second - chunks[c].first ) );
			WRITE_SHORT( rawCount );
			for ( size_t i = chunks[c].first; i < chunks[c].second; ++i )
			{
				const AccessModScan::Object &o = objects[i];
				int flags = 0;
				if ( o.hostile ) flags |= 1;
				if ( o.friendly ) flags |= 2;
				if ( o.attacking ) flags |= 4;
				if ( o.visible ) flags |= 8;
				WRITE_SHORT( o.id );
				WRITE_STRING( AccessModUserMsg::TruncateBytes( o.className, 31 ).c_str() );
				WRITE_STRING( AccessModUserMsg::TruncateBytes( o.entityName, 31 ).c_str() );
				WRITE_STRING( AccessModUserMsg::TruncateBytes( o.modelName, 47 ).c_str() );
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
	}
	{
		int people = 0;
		int vending = 0;
		for ( size_t i = 0; i < objects.size(); ++i )
		{
			if ( AccessModScan::IsPersonClass( objects[i].className ) )
				++people;
			if ( AccessModScan::IsVendingMachine( objects[i] ) )
				++vending;
		}
		AccessModLog::Write(
			"Szkenner pillanatkep kuldve: %d objektum, ebbol ember %d, "
			"uditoautomata %d, nyers_entitas=%d, %d darabban (seq=%d)",
			(int)objects.size(), people, vending, rawCount,
			(int)chunks.size(), seq );
	}
}

static void CC_ScanRequest()
{
	AccessModLog::Write( "Szerver parancs megkapva: accessmod_scan_request" );
	AccessMod_SendScan();
}
static ConCommand accessmod_scan_request( "accessmod_scan_request",
	CC_ScanRequest, "Szkenner pillanatkep kuldese a kliensnek",
	FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );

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

// Útvonaltervezés az odavezetéshez (accessmod_nav_path x y z, illetve
// accessmod_nav_mission <target_class|-> <action>).
//
// Elsődleges forrás: a motorba betöltött AI node-graph (g_pBigAINet,
// CAI_Node + CAI_Link). Az info_node entitásokat a motor betöltéskor
// eltávolítja, ezért entitás-alapú gráf önmagában nem elég: a korábbi
// változat ezért esett vissza egyenes vonalú vezetésre. A node-okból
// A* gráf épül (shared/navigation.h), a játékos és a cél a legközelebbi,
// rálátással elérhető node-okhoz kapcsolódik. Tartalék: ajtó- és
// használható entitások waypoint-gráfja látóvonal-ellenőrzéssel.
// (A vékony látóvonal-ellenőrzést a hull-trace váltotta ki:
// az ülések/ablakok felett átment, a játékos teste nem.)

// Játékosméretű hull-trace: az útvonal-egyszerűsítés csak akkor
// hagyhat ki útpontot, ha a játékos teste is átfér az egyenes
// szakaszon, nem csak egy vékony vonal az ülések/falak felett
// (0.9.9, vasútállomás-bolyongás javítása).
static bool AccessMod_HasHullClearance( const Vector &from,
	const Vector &to, CBasePlayer *pPlayer )
{
	trace_t tr;
	// 0.12.0: MASK_SOLID az NPC-ket (CONTENTS_MONSTER) is tartalmazza,
	// így a sorban álló utasok teste zárta el a bekötést/egyszerűsítést
	// a vasútállomáson, pedig mellettük el lehet menni. Csak a
	// világ/ajtó/mozgatható tárgy számít akadálynak, ember nem.
	// A hull alja 18 egységgel feljebb van: a játékos ekkora
	// lépcsőfokot átlép, a trace ne akadjon el minden küszöbön.
	UTIL_TraceHull( from, to, Vector( -16.0f, -16.0f, 18.0f ),
		Vector( 16.0f, 16.0f, 72.0f ),
		CONTENTS_SOLID | CONTENTS_MOVEABLE | CONTENTS_WINDOW |
			CONTENTS_GRATE,
		pPlayer, COLLISION_GROUP_NONE, &tr );
	return tr.fraction >= 0.99f && !tr.startsolid;
}

static void AccessMod_SendPathMessage( CBasePlayer *pPlayer,
	const std::vector<AccessModNav::Waypoint> &waypoints,
	const Vector &goal, const std::string &goalNameHu, int source,
	const std::string &detailHu = "" )
{
	// 0.9.7: darabolás a 255 bájtos user message korlát miatt.
	// Fejléc darabonként: seq, darabindex, darabszám, összes útpont,
	// forrás, cél xyz, cél neve (első darab), detail-részlet
	// (darabonként legfeljebb 100 bájt, UTF-8 határon vágva),
	// útpontok száma ebben a darabban.
	std::string goalName = AccessModUserMsg::TruncateBytes( goalNameHu, 31 );
	std::vector<std::string> detailParts;
	for ( size_t off = 0; off < detailHu.size(); )
	{
		std::string part = AccessModUserMsg::TruncateBytes(
			detailHu.substr( off ), 100 );
		if ( part.empty() )
			break;
		detailParts.push_back( part );
		off += part.size();
	}
	if ( detailParts.empty() )
		detailParts.push_back( "" );
	// Darabonkénti útpontkapacitás a fejléc mérete alapján.
	std::vector<std::pair<size_t, size_t> > chunks;
	size_t wpOff = 0;
	size_t chunkIdx = 0;
	while ( wpOff < waypoints.size() || chunkIdx < detailParts.size() )
	{
		int header = 5 + 12
			+ (int)( chunkIdx == 0 ? goalName.size() + 1 : 1 )
			+ (int)detailParts[chunkIdx < detailParts.size()
				? chunkIdx : detailParts.size() - 1].size() + 1 + 1;
		int cap = ( AccessModUserMsg::kMaxPayloadBytes - header )
			/ AccessModUserMsg::kWaypointBytes;
		if ( cap < 0 )
			cap = 0;
		size_t take = waypoints.size() - wpOff;
		if ( take > (size_t)cap )
			take = (size_t)cap;
		// Ha még van detail-részlet, de útpont már nincs, üres
		// útpontdarab viszi tovább a szöveget.
		chunks.push_back( std::make_pair( wpOff, wpOff + take ) );
		wpOff += take;
		++chunkIdx;
		if ( chunkIdx > 64 )
			break;
	}
	int seq = ++s_navSeq & 0xFF;
	for ( size_t c = 0; c < chunks.size(); ++c )
	{
		CSingleUserRecipientFilter filter( pPlayer );
		filter.MakeReliable();
		UserMessageBegin( filter, "AccessModNavPath" );
			WRITE_BYTE( seq );
			WRITE_BYTE( (int)c );
			WRITE_BYTE( (int)chunks.size() );
			WRITE_BYTE( (int)waypoints.size() );
			WRITE_BYTE( source );
			WRITE_FLOAT( goal.x );
			WRITE_FLOAT( goal.y );
			WRITE_FLOAT( goal.z );
			WRITE_STRING( c == 0 ? goalName.c_str() : "" );
			WRITE_STRING( c < detailParts.size()
				? detailParts[c].c_str() : "" );
			WRITE_BYTE( (int)( chunks[c].second - chunks[c].first ) );
			for ( size_t i = chunks[c].first; i < chunks[c].second; ++i )
			{
				WRITE_FLOAT( waypoints[i].pos.x );
				WRITE_FLOAT( waypoints[i].pos.y );
				WRITE_FLOAT( waypoints[i].pos.z );
				WRITE_BYTE( waypoints[i].kind );
			}
		MessageEnd();
	}
	AccessModLog::Write(
		"Utvonal uzenet kuldve: forras=%d utpont=%d darab=%d seq=%d cel=%s",
		source, (int)waypoints.size(), (int)chunks.size(), seq,
		goalName.c_str() );
}

// Útvonal egyszerűsítése: köztes útpont kihagyható, ha egyenes
// látóvonal van a két szomszédja között (string pulling). Ajtó/lift/
// létra útpontot soha nem hagyunk ki, mert ott cselekedni kell.
static std::vector<AccessModNav::Waypoint> AccessMod_SimplifyPath(
	const std::vector<AccessModNav::Waypoint> &path, CBasePlayer *pPlayer )
{
	if ( path.size() <= 2 )
		return path;
	std::vector<AccessModNav::Waypoint> out;
	out.push_back( path[0] );
	size_t anchor = 0;
	for ( size_t i = 2; i < path.size(); ++i )
	{
		bool keepMiddle = path[i - 1].kind != AccessModNav::WP_NORMAL;
		// Éles kanyar vagy hosszú szakasz köztes pontját megtartjuk:
		// a sarkok átvágása falnak/ülésnek vezette a karaktert.
		AccessModNav::Vec3 segA(
			path[i - 1].pos.x - path[anchor].pos.x,
			path[i - 1].pos.y - path[anchor].pos.y, 0.0f );
		AccessModNav::Vec3 segB(
			path[i].pos.x - path[i - 1].pos.x,
			path[i].pos.y - path[i - 1].pos.y, 0.0f );
		float lenA = AccessModNav::Dist2D( segA, AccessModNav::Vec3() );
		float lenB = AccessModNav::Dist2D( segB, AccessModNav::Vec3() );
		if ( lenA > 12.0f * 39.37f || lenB > 12.0f * 39.37f )
			keepMiddle = true;
		if ( lenA > 1.0f && lenB > 1.0f )
		{
			float dot = ( segA.x * segB.x + segA.y * segB.y ) /
				( lenA * lenB );
			if ( dot < 0.82f ) // ~35 foknál élesebb kanyar
				keepMiddle = true;
		}
		Vector a( path[anchor].pos.x, path[anchor].pos.y,
			path[anchor].pos.z + 2.0f );
		Vector b( path[i].pos.x, path[i].pos.y, path[i].pos.z + 2.0f );
		if ( keepMiddle || !AccessMod_HasHullClearance( a, b, pPlayer ) )
		{
			out.push_back( path[i - 1] );
			anchor = i - 1;
		}
	}
	out.push_back( path.back() );
	return out;
}

static std::vector<AccessModNav::Waypoint> AccessMod_PlanAiPath(
	CBasePlayer *pPlayer, const Vector &start, const Vector &goal,
	int &outNodeCount, int &outLinkCount,
	const Vector *pAvoid = NULL )
{
	outNodeCount = 0;
	outLinkCount = 0;
	std::vector<AccessModNav::Waypoint> empty;
	if ( !g_pBigAINet || g_pBigAINet->NumNodes() <= 0 )
		return empty;

	// Ajtók pozíciói: a közelükben lévő node ajtó-útpont lesz, hogy a
	// kliens megálljon és használja az ajtót.
	std::vector<Vector> doors;
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		const char *pClass = pEnt->GetClassname();
		if ( pClass && AccessModScan::IsDoorClass( pClass ) )
			doors.push_back( pEnt->WorldSpaceCenter() );
	}

	AccessModNav::Graph graph;
	std::vector<int> nodeIndex; // AI node id -> graph index, -1 ha kihagyva
	int numAi = g_pBigAINet->NumNodes();
	nodeIndex.assign( (size_t)numAi, -1 );
	for ( int i = 0; i < numAi; ++i )
	{
		CAI_Node *pNode = g_pBigAINet->GetNode( i, false );
		if ( !pNode )
			continue;
		if ( pNode->GetType() != NODE_GROUND &&
			pNode->GetType() != NODE_CLIMB )
			continue;
		Vector o = pNode->GetOrigin();
		// Újratervezéskor az elakadt útpont környékét kizárjuk,
		// különben a determinisztikus A* ugyanazt a járhatatlan
		// útvonalat adja vissza újra és újra.
		if ( pAvoid && o.DistTo( *pAvoid ) < 60.0f &&
			o.DistTo( start ) > 60.0f && o.DistTo( goal ) > 60.0f )
			continue;
		int kind = AccessModNav::WP_NORMAL;
		if ( pNode->GetType() == NODE_CLIMB )
			kind = AccessModNav::WP_LADDER;
		else
		{
			for ( size_t d = 0; d < doors.size(); ++d )
			{
				if ( o.DistTo( doors[d] ) < 64.0f )
				{
					kind = AccessModNav::WP_DOOR;
					break;
				}
			}
		}
		nodeIndex[(size_t)i] = graph.AddNode(
			AccessModNav::Vec3( o.x, o.y, o.z ), kind );
	}
	outNodeCount = graph.NodeCount();
	if ( outNodeCount == 0 )
		return empty;
	for ( int i = 0; i < numAi; ++i )
	{
		int from = nodeIndex[(size_t)i];
		if ( from < 0 )
			continue;
		CAI_Node *pNode = g_pBigAINet->GetNode( i, false );
		if ( !pNode )
			continue;
		for ( int l = 0; l < pNode->NumLinks(); ++l )
		{
			CAI_Link *pLink = pNode->GetLinkByIndex( l );
			if ( !pLink )
				continue;
			// Kikapcsolt (dinamikus) link: zárt ajtó/kapu mögötti
			// kapcsolat. Eddig ezeken át is terveztünk, így az
			// útvonal zárt forgókapun/kihallgatóajtón át vezetett.
			if ( pLink->m_LinkInfo & bits_LINK_OFF )
				continue;
			int destId = pLink->DestNodeID( i );
			if ( destId < 0 || destId >= numAi )
				continue;
			int to = nodeIndex[(size_t)destId];
			if ( to < 0 )
				continue;
			float cost = AccessModNav::Dist( graph.GetNode( from ).pos,
				graph.GetNode( to ).pos );
			if ( graph.GetNode( to ).kind == AccessModNav::WP_LADDER )
				cost *= 1.5f;
			if ( graph.GetNode( to ).kind == AccessModNav::WP_DOOR )
				cost += 50.0f;
			graph.AddEdge( from, to, cost );
			++outLinkCount;
		}
	}

	int startNode = graph.AddNode(
		AccessModNav::Vec3( start.x, start.y, start.z ) );
	int goalNode = graph.AddNode(
		AccessModNav::Vec3( goal.x, goal.y, goal.z ),
		AccessModNav::WP_GOAL );

	// Játékos/cél bekötése a legközelebbi node-okhoz rálátással;
	// rálátás nélkül csak a legközelebbi néhányhoz, felárral.
	struct Cand { int idx; float dist; bool los; };
	for ( int pass = 0; pass < 2; ++pass )
	{
		Vector point = pass == 0 ? start : goal;
		std::vector<Cand> cands;
		for ( int i = 0; i < outNodeCount; ++i )
		{
			AccessModNav::Vec3 np = graph.GetNode( i ).pos;
			float d = point.DistTo( Vector( np.x, np.y, np.z ) );
			if ( d > 25.0f * 39.37f )
				continue;
			Cand c;
			c.idx = i;
			c.dist = d;
			// Nem vékony látóvonal (+36 magasságban átment az
			// ülések/ablakok felett), hanem játékosméretű hull:
			// a bekötő szakasz is járható kell legyen.
			c.los = AccessMod_HasHullClearance(
				Vector( point.x, point.y, point.z + 2.0f ),
				Vector( np.x, np.y, np.z + 2.0f ), pPlayer );
			cands.push_back( c );
		}
		std::sort( cands.begin(), cands.end(),
			[]( const Cand &a, const Cand &b ) { return a.dist < b.dist; } );
		int linked = 0;
		for ( size_t i = 0; i < cands.size() && linked < 10; ++i )
		{
			// Rálátás nélküli bekötés falon át vezetett útvonalat
			// adott (vonat belsejéből peron-node-ra). Csak akkor
			// engedjük, ha egyetlen rálátásos jelölt sincs, és
			// akkor is csak a legközelebbire (0.9.9).
			if ( !cands[i].los && linked >= 1 )
				continue;
			if ( !cands[i].los )
			{
				bool anyLos = false;
				for ( size_t j = 0; j < cands.size(); ++j )
					if ( cands[j].los ) { anyLos = true; break; }
				if ( anyLos )
					continue;
			}
			float cost = cands[i].dist + ( cands[i].los ? 0.0f : 400.0f );
			if ( pass == 0 )
				graph.AddEdge( startNode, cands[i].idx, cost );
			else
				graph.AddEdge( cands[i].idx, goalNode, cost );
			++linked;
		}
		AccessModLog::Write(
			"Odavezetes AI graf bekotes: %s jelolt=%d bekotve=%d",
			pass == 0 ? "jatekos" : "cel", (int)cands.size(), linked );
	}

	// Közvetlen szakasz, ha a játékos teste átfér rajta: rövid
	// céloknál ne kerüljünk node-ok felé (0.12.0).
	if ( AccessMod_HasHullClearance(
			Vector( start.x, start.y, start.z + 2.0f ),
			Vector( goal.x, goal.y, goal.z + 2.0f ), pPlayer ) )
		graph.AddEdge( startNode, goalNode,
			start.DistTo( goal ) );

	// 0.12.0: az AI-linkek NPC-knek készültek: átvezethetnek
	// forgókapun, zárt (de nem LINK_OFF) ajtón, kerítésen, ugró/
	// mászó kapcsolaton, ahol a játékos teste nem fér át. Ezért a
	// kész útvonal minden szakaszát hull-trace-szel ellenőrizzük;
	// a járhatatlan élt kizárva újratervezünk (legfeljebb 12 kör).
	// Ajtó/létra útpontnál és nagy szintkülönbségnél nem zárunk ki:
	// ott a kliens használ/mászik, a trace zárt ajtón fennakadna.
	AccessModNav::PathResult path;
	std::vector<std::pair<int, int> > blockedEdges;
	for ( int attempt = 0; attempt < 12; ++attempt )
	{
		path = AccessModNav::FindPath( graph, startNode, goalNode,
			std::vector<int>(), blockedEdges );
		if ( !path.found || path.nodeIds.size() < 2 )
			break;
		bool replanned = false;
		for ( size_t i = 1; i < path.nodeIds.size(); ++i )
		{
			int fromId = path.nodeIds[i - 1];
			int toId = path.nodeIds[i];
			const AccessModNav::Node &a = graph.GetNode( fromId );
			const AccessModNav::Node &b = graph.GetNode( toId );
			if ( a.kind == AccessModNav::WP_DOOR ||
				b.kind == AccessModNav::WP_DOOR ||
				a.kind == AccessModNav::WP_LADDER ||
				b.kind == AccessModNav::WP_LADDER )
				continue;
			if ( fabsf( a.pos.z - b.pos.z ) > 56.0f )
				continue; // lépcső/rampa: a hull fennakadna rajta
			if ( !AccessMod_HasHullClearance(
					Vector( a.pos.x, a.pos.y, a.pos.z + 2.0f ),
					Vector( b.pos.x, b.pos.y, b.pos.z + 2.0f ),
					pPlayer ) )
			{
				blockedEdges.push_back(
					std::make_pair( fromId, toId ) );
				AccessModLog::Write(
					"Odavezetes jarhatatlan AI-el kizarva: "
					"%.0f %.0f %.0f -> %.0f %.0f %.0f",
					a.pos.x, a.pos.y, a.pos.z,
					b.pos.x, b.pos.y, b.pos.z );
				replanned = true;
				break;
			}
		}
		if ( !replanned )
			break;
	}
	if ( !path.found || path.waypoints.size() < 2 )
		return empty;
	std::vector<AccessModNav::Waypoint> waypoints = path.waypoints;
	waypoints.erase( waypoints.begin() ); // játékos kezdőpontja nem útpont
	waypoints.back().pos = AccessModNav::Vec3( goal.x, goal.y, goal.z );
	waypoints.back().kind = AccessModNav::WP_GOAL;
	return AccessMod_SimplifyPath( waypoints, pPlayer );
}

static std::vector<AccessModNav::Waypoint> AccessMod_PlanEntityPath(
	CBasePlayer *pPlayer, const Vector &start, const Vector &goal )
{
	struct WaypointEnt { Vector pos; int kind; float score; };
	std::vector<WaypointEnt> ents;
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		const char *pClass = pEnt->GetClassname();
		if ( !pClass )
			continue;
		std::string cls = pClass;
		int kind = AccessModNav::WP_NORMAL;
		bool isWaypoint = AccessModScan::IsDoorClass( cls ) ||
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
	const float kMaxEdgeUnits = 30.0f * 39.37f;
	for ( int i = 0; i < graph.NodeCount(); ++i )
	{
		for ( int j = i + 1; j < graph.NodeCount(); ++j )
		{
			AccessModNav::Vec3 a = graph.GetNode( i ).pos;
			AccessModNav::Vec3 b = graph.GetNode( j ).pos;
			float dist = AccessModNav::Dist( a, b );
			if ( dist > kMaxEdgeUnits )
				continue;
			if ( !AccessMod_HasHullClearance(
				Vector( a.x, a.y, a.z + 2.0f ),
				Vector( b.x, b.y, b.z + 2.0f ), pPlayer ) )
				continue;
			float cost = dist;
			if ( graph.GetNode( i ).kind == AccessModNav::WP_DOOR ||
				graph.GetNode( j ).kind == AccessModNav::WP_DOOR )
				cost += 100.0f;
			graph.AddLink( i, j, cost );
		}
	}
	AccessModNav::PathResult path = AccessModNav::FindPath( graph, 0,
		goalNode, std::vector<int>() );
	std::vector<AccessModNav::Waypoint> waypoints;
	if ( path.found )
	{
		waypoints = path.waypoints;
		if ( waypoints.size() > 1 )
			waypoints.erase( waypoints.begin() );
		if ( !waypoints.empty() )
		{
			waypoints.back().pos =
				AccessModNav::Vec3( goal.x, goal.y, goal.z );
			waypoints.back().kind = AccessModNav::WP_GOAL;
		}
	}
	return waypoints;
}

void AccessMod_SendNavPath( const Vector &goal,
	const std::string &goalNameHu, const std::string &detailHu = "",
	const Vector *pAvoid = NULL )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;
	Vector start = pPlayer->GetAbsOrigin();
	int nodeCount = 0, linkCount = 0;
	std::vector<AccessModNav::Waypoint> waypoints =
		AccessMod_PlanAiPath( pPlayer, start, goal, nodeCount, linkCount,
			pAvoid );
	int source = 0;
	if ( waypoints.empty() )
	{
		waypoints = AccessMod_PlanEntityPath( pPlayer, start, goal );
		source = 1;
	}
	if ( waypoints.empty() )
		source = 2;
	// Útpontokat nem ritkítunk mintavétellel: az sarkokat vágott
	// át. A darabolt üzenet 128 útpontot is elbír (0.9.9).
	if ( waypoints.size() > 128 )
	{
		AccessModNav::Waypoint goalWp = waypoints.back();
		waypoints.resize( 127 );
		waypoints.push_back( goalWp );
	}
	for ( size_t i = 0; i < waypoints.size(); ++i )
		AccessModLog::Write(
			"Utvonal utpont %d/%d: %.0f %.0f %.0f kind=%d",
			(int)i + 1, (int)waypoints.size(), waypoints[i].pos.x,
			waypoints[i].pos.y, waypoints[i].pos.z, waypoints[i].kind );
	AccessModLog::Write(
		"Odavezetes utvonal: cel=%s pozicio=%.0f %.0f %.0f forras=%d "
		"ai_node=%d ai_link=%d utpont=%d jatekos=%.0f %.0f %.0f",
		goalNameHu.c_str(), goal.x, goal.y, goal.z, source,
		nodeCount, linkCount, (int)waypoints.size(),
		start.x, start.y, start.z );
	AccessMod_SendPathMessage( pPlayer, waypoints, goal, goalNameHu, source, detailHu );
}

// Küldetéscél feloldása teljes pályás kereséssel (0.9.1).
// A jelöltlista minden entitást tartalmaz távolságkorlát nélkül; a
// réteges feloldás (shared/goal_resolution.h) név, név-minta, osztály,
// alias, akció-kategória, kijárat, landmark és előrefelé eső ajtó
// sorrendben keres. A jelölteket és az eredményt részletesen naplózzuk,
// a kliens pedig bemondja, milyen célt találtunk vagy miért nem.
static std::vector<AccessModGoal::Candidate> AccessMod_CollectCandidates(
	CBasePlayer *pPlayer )
{
	std::vector<AccessModGoal::Candidate> out;
	Vector start = pPlayer->GetAbsOrigin();
	QAngle eyeAngles = pPlayer->EyeAngles();
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt != NULL;
		pEnt = gEntList.NextEnt( pEnt ) )
	{
		if ( pEnt == pPlayer || !pEnt->GetClassname() )
			continue;
		AccessModGoal::Candidate c;
		c.id = pEnt->entindex();
		c.className = pEnt->GetClassname();
		c.entityName = pEnt->GetEntityName().ToCStr();
		c.modelName = STRING( pEnt->GetModelName() );
		Vector center = pEnt->WorldSpaceCenter();
		Vector origin = pEnt->GetAbsOrigin();
		// NPC/tárgy célja a lába, trigger/ajtó célja a középpont
		// vízszintes vetülete a játékos szintjére.
		Vector goal = origin;
		if ( c.className == "trigger_changelevel" ||
			c.className == "info_landmark" ||
			AccessModScan::IsDoorClass( c.className ) ||
			c.className == "func_useableladder" ||
			c.className == "func_ladder" )
			goal = Vector( center.x, center.y, start.z );
		c.pos[0] = goal.x; c.pos[1] = goal.y; c.pos[2] = goal.z;
		c.distanceMeters = start.DistTo( goal ) / 39.37f;
		Vector delta = goal - start;
		c.bearingDeg = eyeAngles.y - atan2f( delta.y, delta.x ) * 180.0f / 3.14159265f;
		while ( c.bearingDeg > 180.0f ) c.bearingDeg -= 360.0f;
		while ( c.bearingDeg < -180.0f ) c.bearingDeg += 360.0f;
		c.health = pEnt->GetHealth();
		c.owned = pEnt->GetOwnerEntity() != NULL;
		out.push_back( c );
	}
	return out;
}

static void AccessMod_LogCandidates(
	const std::vector<AccessModGoal::Candidate> &all,
	const AccessModGoal::Query &q, const AccessModGoal::Result &r )
{
	AccessModLog::Write(
		"Cel-feloldas keres: lepes=%s action=%s target_class=%s "
		"target_name=%s jelolt_osszes=%d talalt=%d retege=%d ok=%s",
		q.stepId.c_str(), q.action.c_str(), q.targetClass.c_str(),
		q.targetName.c_str(), (int)all.size(), r.found ? 1 : 0,
		r.tier, r.reasonHu.c_str() );
	for ( size_t i = 0; i < r.nearest.size(); ++i )
	{
		const AccessModGoal::Candidate &c = r.nearest[i];
		AccessModLog::Write(
			"Cel-jelolt %d: class=%s nev=%s modell=%s tav_m=%.1f "
			"irany_fok=%.0f pozicio=%.0f %.0f %.0f egeszseg=%d",
			(int)i + 1, c.className.c_str(), c.entityName.c_str(),
			c.modelName.c_str(), c.distanceMeters, c.bearingDeg,
			c.pos[0], c.pos[1], c.pos[2], c.health );
	}
	if ( r.found )
		AccessModLog::Write(
			"Cel-feloldas eredmeny: class=%s nev=%s modell=%s tav_m=%.1f "
			"irany_fok=%.0f pozicio=%.0f %.0f %.0f",
			r.best.className.c_str(), r.best.entityName.c_str(),
			r.best.modelName.c_str(), r.best.distanceMeters,
			r.best.bearingDeg, r.best.pos[0], r.best.pos[1],
			r.best.pos[2] );
}

void AccessMod_SendMissionNav( const AccessModGoal::Query &q,
	bool diagnoseOnly )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;
	Vector start = pPlayer->GetAbsOrigin();
	std::vector<AccessModGoal::Candidate> all =
		AccessMod_CollectCandidates( pPlayer );
	AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
	AccessMod_LogCandidates( all, q, r );
	std::string nearest = AccessModGoal::NearestSummaryHu( r );
	if ( diagnoseOnly )
	{
		std::string detail;
		if ( r.found )
		{
			char buf[1024];
			snprintf( buf, sizeof( buf ),
				"Diagnosztika: a küldetéscél feloldható. Talált cél: "
				"%s, %s alapján. %s",
				AccessModGoal::DescribeHu( r.best ).c_str(),
				r.reasonHu.c_str(), nearest.c_str() );
			detail = buf;
		}
		else
		{
			detail = "Diagnosztika: a küldetéscél nem oldható fel: " +
				r.reasonHu + ". " + nearest +
				" A részletek az accessmod_server.log fájlban vannak.";
		}
		std::vector<AccessModNav::Waypoint> empty;
		AccessMod_SendPathMessage( pPlayer, empty, start,
			"diagnosztika", 3, detail );
		return;
	}
	if ( !r.found )
	{
		std::vector<AccessModNav::Waypoint> empty;
		std::string detail = "Nem találtam célt: " + r.reasonHu + ". " +
			nearest + " Nyomd meg az I billentyűt a diagnosztikához, "
			"vagy lépj tovább a feladattal az F12 billentyűvel.";
		AccessMod_SendPathMessage( pPlayer, empty, start,
			"a következő feladat célja", 2, detail );
		return;
	}
	Vector goal( r.best.pos[0], r.best.pos[1], r.best.pos[2] );
	std::string goalNameHu = AccessModGoal::NameHu( r.best );
	char detailBuf[1024];
	snprintf( detailBuf, sizeof( detailBuf ),
		"Talált cél: %s, %s alapján.",
		AccessModGoal::DescribeHu( r.best ).c_str(),
		r.reasonHu.c_str() );
	AccessMod_SendNavPath( goal, goalNameHu, detailBuf );
}

// Akadály-bemondás (0.9.2): előrenéző trace középen/balra/jobbra.
// mode: 0 = lekérdezés (O billentyű), 1 = automatikus közeledés
// (csak közeli akadálynál válaszol), 2 = ütközés.
static AccessModObstacle::Hit AccessMod_TraceObstacle(
	CBasePlayer *pPlayer, float yawOffsetDeg, float rangeMeters )
{
	AccessModObstacle::Hit h;
	Vector eye = pPlayer->EyePosition();
	// Mellkasmagasságból nézünk előre, hogy a padló ne legyen akadály.
	eye.z -= 18.0f;
	QAngle angles = pPlayer->EyeAngles();
	angles.x = 0.0f;
	angles.y += yawOffsetDeg;
	Vector forward;
	AngleVectors( angles, &forward );
	Vector end = eye + forward * ( rangeMeters * 39.37f );
	trace_t tr;
	UTIL_TraceLine( eye, end, MASK_SOLID, pPlayer,
		COLLISION_GROUP_NONE, &tr );
	if ( tr.fraction >= 0.999f )
		return h;
	h.hit = true;
	h.distanceMeters = tr.fraction * rangeMeters;
	if ( tr.m_pEnt )
	{
		h.className = tr.m_pEnt->GetClassname()
			? tr.m_pEnt->GetClassname() : "";
		h.entityName = tr.m_pEnt->GetEntityName().ToCStr();
		h.modelName = STRING( tr.m_pEnt->GetModelName() );
	}
	if ( tr.surface.name )
		h.surfaceName = tr.surface.name;
	return h;
}

static void CC_ObstacleRequest( const CCommand &args )
{
	AccessModLog::Write( "Szerver parancs megkapva: "
		"accessmod_obstacle_request mode=%s",
		args.ArgC() > 1 ? args[1] : "0" );
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;
	int mode = args.ArgC() > 1 ? atoi( args[1] ) : 0;
	AccessModObstacle::Hit front =
		AccessMod_TraceObstacle( pPlayer, 0.0f, 12.0f );
	AccessModObstacle::Hit left =
		AccessMod_TraceObstacle( pPlayer, 45.0f, 8.0f );
	AccessModObstacle::Hit right =
		AccessMod_TraceObstacle( pPlayer, -45.0f, 8.0f );
	std::string detail;
	if ( mode == 1 )
	{
		// Automatikus: csak közeli akadálynál szólunk; a kliens
		// spamvédelme dönt a bemondásról, itt a szöveg készül.
		if ( !front.hit || front.distanceMeters > 3.5f )
			return;
		detail = AccessModObstacle::DescribeHu( front,
			"Akadály előtted:" );
	}
	else if ( mode == 2 )
		detail = AccessModObstacle::CollisionHu( front, left, right );
	else
		detail = AccessModObstacle::QueryHu( front, left, right );
	AccessModLog::Write(
		"Akadaly trace: mode=%d elol=%s/%s/%s tav_m=%.1f bal=%s tav_m=%.1f "
		"jobb=%s tav_m=%.1f uzenet=%s",
		mode, front.className.c_str(), front.entityName.c_str(),
		front.modelName.c_str(), front.distanceMeters,
		left.className.c_str(), left.distanceMeters,
		right.className.c_str(), right.distanceMeters,
		detail.c_str() );
	std::vector<AccessModNav::Waypoint> empty;
	Vector start = pPlayer->GetAbsOrigin();
	// source=4: akadály-bemondás, mozgás nem indul.
	AccessMod_SendPathMessage( pPlayer, empty, start, "akadály", 4,
		detail );
}
static ConCommand accessmod_obstacle_request(
	"accessmod_obstacle_request", CC_ObstacleRequest,
	"Akadaly elotted: trace bemondas (0 lekerdezes, 1 auto, 2 utkozes)",
	FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );


// Ajtóhasználat-bemondás (0.9.5): E megnyomásakor a kliens
// accessmod_use_check 0 kérést küld, 0,7 mp múlva accessmod_use_check 1
// ellenőrzést. A szerver trace-szel nézi, mi van a játékos előtt;
// ajtónál eltárolja a helyzetet/szöget, az ellenőrzéskor a
// változásból mondja: kinyitva, bezárva, vagy nem mozdult
// (zárva van). Ha nincs használható tárgy, azt is bemondja.
static int s_useDoorIndex = -1;
static Vector s_useDoorOrigin;
static QAngle s_useDoorAngles;
static std::string s_useDoorClass;

static bool AccessMod_IsDoorClass( const std::string &cls )
{
	return cls.find( "door" ) != std::string::npos ||
		cls == "func_movelinear";
}

static void CC_UseCheck( const CCommand &args )
{
	int mode = args.ArgC() > 1 ? atoi( args[1] ) : 0;
	AccessModLog::Write( "Szerver parancs megkapva: "
		"accessmod_use_check mode=%d", mode );
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return;
	std::vector<AccessModNav::Waypoint> empty;
	Vector start = pPlayer->GetAbsOrigin();
	if ( mode == 1 )
	{
		if ( s_useDoorIndex < 0 )
			return;
		CBaseEntity *pDoor = NULL;
		for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt;
			pEnt = gEntList.NextEnt( pEnt ) )
			if ( pEnt->entindex() == s_useDoorIndex )
			{
				pDoor = pEnt;
				break;
			}
		s_useDoorIndex = -1;
		if ( !pDoor )
			return;
		Vector o = pDoor->GetAbsOrigin();
		QAngle a = pDoor->GetAbsAngles();
		float moved = o.DistTo( s_useDoorOrigin );
		float turned = fabsf( a.y - s_useDoorAngles.y ) +
			fabsf( a.x - s_useDoorAngles.x ) +
			fabsf( a.z - s_useDoorAngles.z );
		std::string detail;
		if ( moved > 4.0f || turned > 3.0f )
			detail = "Ajtó kinyitva.";
		else
			detail = "Az ajtó nem mozdult: zárva van, vagy "
				"másik oldalról nyílik. Próbáld közelebbről, "
				"szemben állva az E billentyűt.";
		AccessModLog::Write( "Ajto ellenorzes: class=%s moved=%.1f "
			"turned=%.1f uzenet=%s", s_useDoorClass.c_str(),
			moved, turned, detail.c_str() );
		AccessMod_SendPathMessage( pPlayer, empty, start, "ajtó", 4,
			detail );
		return;
	}
	AccessModObstacle::Hit front =
		AccessMod_TraceObstacle( pPlayer, 0.0f, 2.5f );
	s_useDoorIndex = -1;
	if ( front.hit && AccessModObstacle::NameHu( front ) ==
		"üdítőautomata" && !AccessMod_IsDoorClass( front.className ) )
	{
		AccessModLog::Write( "Uditoautomata hasznalat: class=%s "
			"nev=%s modell=%s tav_m=%.1f", front.className.c_str(),
			front.entityName.c_str(), front.modelName.c_str(),
			front.distanceMeters );
		AccessMod_SendPathMessage( pPlayer, empty, start,
			"üdítőautomata", 4,
			"Üdítőautomata előtted. Kleiner laborjában ez rejti a "
			"titkos bejáratot: Alyx nyitja ki, utána menj át rajta "
			"a laborba. A B akciósegítség odavezet és átvezet." );
		return;
	}
	if ( front.hit && AccessMod_IsDoorClass( front.className ) )
	{
		// Ajtó előttünk: eltároljuk, az ellenőrzés mondja az
		// eredményt. A tényleges nyitást a játékos E-je végzi.
		Vector eye = pPlayer->EyePosition();
		QAngle angles = pPlayer->EyeAngles();
		angles.x = 0.0f;
		Vector forward;
		AngleVectors( angles, &forward );
		trace_t tr;
		UTIL_TraceLine( eye, eye + forward * 100.0f, MASK_SOLID,
			pPlayer, COLLISION_GROUP_NONE, &tr );
		if ( tr.m_pEnt )
		{
			s_useDoorIndex = tr.m_pEnt->entindex();
			s_useDoorOrigin = tr.m_pEnt->GetAbsOrigin();
			s_useDoorAngles = tr.m_pEnt->GetAbsAngles();
			s_useDoorClass = front.className;
		}
		AccessModLog::Write( "Ajto hasznalat: class=%s nev=%s "
			"modell=%s tav_m=%.1f", front.className.c_str(),
			front.entityName.c_str(), front.modelName.c_str(),
			front.distanceMeters );
		return; // bemondás az ellenőrzéskor (0,7 mp)
	}
	if ( front.hit && ( front.className.find( "button" ) !=
			std::string::npos ||
		front.className.find( "lever" ) != std::string::npos ||
		front.className == "func_healthcharger" ||
		front.className == "func_recharge" ) )
	{
		AccessMod_SendPathMessage( pPlayer, empty, start,
			"használható tárgy", 4,
			"Használható tárgy előtted: " +
			AccessModObstacle::NameHu( front ) + "." );
		return;
	}
	AccessMod_SendPathMessage( pPlayer, empty, start, "használat", 4,
		"Nincs használható tárgy előtted. Fordulj az ajtó vagy "
		"tárgy felé, menj közelebb, és nyomd meg újra az E "
		"billentyűt." );
}
static ConCommand accessmod_use_check(
	"accessmod_use_check", CC_UseCheck,
	"Ajtohasznalat bemondasa (0 hasznalat, 1 ellenorzes)",
	FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );

static void CC_NavPath( const CCommand &args )
{
	AccessModLog::Write( "Szerver parancs megkapva: accessmod_nav_path "
		"argc=%d", args.ArgC() );
	if ( args.ArgC() < 4 )
	{
		Warning( "[AccessMod] Hasznalat: accessmod_nav_path x y z\n" );
		return;
	}
	Vector goal( (float)atof( args[1] ), (float)atof( args[2] ),
		(float)atof( args[3] ) );
	// Opcionális kerülendő pont (elakadt útpont újratervezéskor).
	if ( args.ArgC() >= 7 )
	{
		Vector avoid( (float)atof( args[4] ), (float)atof( args[5] ),
			(float)atof( args[6] ) );
		AccessModLog::Write(
			"Odavezetes ujratervezes kerulendo ponttal: %.0f %.0f %.0f",
			avoid.x, avoid.y, avoid.z );
		AccessMod_SendNavPath( goal, "a kiválasztott cél", "", &avoid );
		return;
	}
	AccessMod_SendNavPath( goal, "a kiválasztott cél" );
}

static AccessModGoal::Query AccessMod_ParseGoalQuery(
	const CCommand &args )
{
	// accessmod_nav_mission <target_class|-> <target_name|-> <action> <step_id|->
	// Régi alak (0.9.0): <target_class|-> <action>
	AccessModGoal::Query q;
	q.targetClass = args.ArgC() > 1 ? args[1] : "-";
	if ( args.ArgC() > 3 )
	{
		q.targetName = args[2];
		q.action = args[3];
		q.stepId = args.ArgC() > 4 ? args[4] : "-";
	}
	else
	{
		q.targetName = "-";
		q.action = args.ArgC() > 2 ? args[2] : "goto";
		q.stepId = "-";
	}
	return q;
}

static void CC_NavMission( const CCommand &args )
{
	AccessModLog::Write( "Szerver parancs megkapva: "
		"accessmod_nav_mission argc=%d class=%s nev=%s action=%s",
		args.ArgC(), args.ArgC() > 1 ? args[1] : "-",
		args.ArgC() > 2 ? args[2] : "-",
		args.ArgC() > 3 ? args[3] : "-" );
	AccessMod_SendMissionNav( AccessMod_ParseGoalQuery( args ), false );
}

static void CC_Diagnose( const CCommand &args )
{
	AccessModLog::Write( "Szerver parancs megkapva: "
		"accessmod_diagnose_request argc=%d", args.ArgC() );
	AccessMod_SendMissionNav( AccessMod_ParseGoalQuery( args ), true );
}
static ConCommand accessmod_diagnose_request( "accessmod_diagnose_request",
	CC_Diagnose,
	"Diagnosztika: kozeli entitasok es kuldetescel-feloldas bemondasa",
	FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );

static ConCommand accessmod_nav_mission( "accessmod_nav_mission",
	CC_NavMission,
	"Odavezetes a kuldetescelhoz (target_class target_name action step_id), AccessModNavPath uzenet",
	FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );
static ConCommand accessmod_nav_path( "accessmod_nav_path", CC_NavPath,
	"Utvonaltervezes az odavezetes celjahoz (x y z), AccessModNavPath uzenet",
	FCVAR_GAMEDLL | FCVAR_CLIENTCMD_CAN_EXECUTE );
