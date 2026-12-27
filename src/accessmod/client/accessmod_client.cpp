#include "cbase.h"
#include "accessmod_client.h"
#include "speech.h"
#include "mission_guide.h"
#include "scene_guide.h"
#include "../shared/scene_monitor.h"
#include "../shared/accessmod_log.h"
#include "../shared/accessmod_bootstrap.h"
#include "../shared/health_monitor.h"
#include "../shared/campaign.h"
#include "../shared/spoken_menu.h"
#include "../shared/key_bindings.h"
#include "../shared/menu_key_poll.h"
#include "../shared/map_load_watch.h"
#include "../shared/targeting.h"
#include "../shared/scanner.h"
#include "../shared/navigation.h"
#include "../shared/move_command.h"
#include "usercmd.h"
#include "../shared/action_assist.h"
#include "../shared/automission.h"
#include "../shared/version.h"
#include "../shared/usermsg_chunk.h"
#include "c_baseplayer.h"
#include "c_baseentity.h"
#include "c_basecombatweapon.h"
#include "igamesystem.h"
#include "cdll_client_int.h"
#include "usermessages.h"
#include "IGameUIFuncs.h"            // gameuifuncs (csak forward deklaráció a cdll_client_int.h-ban)
#include "tier2/tier2.h"              // g_pInputSystem
#include "inputsystem/iinputsystem.h" // billentyűrögzítés (ButtonCode)
#include "inputsystem/ButtonCode.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <vector>
#include <algorithm>

// 0.10.3: legkorabbi bootstrap-naplo, meg a convarok elott.
static AccessModBootstrap::Marker s_bootstrapMarker( "client.dll", ACCESSMOD_VERSION );

// --- Beállítások (convarok) -------------------------------------------------
// Harcsegítség fokozatai: 0 = csak bemondás, 1 = célzás rásegítés,
// 2 = teljes automatikus célzás, 3 = automatikus tűzharc. A tüzelés
// biztonsági okból külön kapcsolót is igényel (accessmod_combat_auto_fire).
static ConVar accessmod_speech_enabled( "accessmod_speech_enabled", "1", FCVAR_ARCHIVE, "AccessMod beszéd ki/be" );
static ConVar accessmod_combat_assist( "accessmod_combat_assist", "1", FCVAR_ARCHIVE,
	"Harcsegítség foka: 0=csak bemondás, 1=célzás rásegítés, 2=teljes automatikus célzás, 3=automatikus tűzharc" );
static ConVar accessmod_combat_auto_fire( "accessmod_combat_auto_fire", "0", FCVAR_ARCHIVE, "Automatikus tüzelés célra rögzítéskor" );
static ConVar accessmod_adaptive_help( "accessmod_adaptive_help", "1", FCVAR_ARCHIVE,
	"Adaptív segítség felajánlása többszöri halál/elakadás után (soha nem kényszerít)" );
// Frissítésellenőrzés: csak értesítés, a frissítés soha nem történik
// meg a felhasználó jóváhagyása nélkül. M0-ban a mod a cfg mappában
// lévő accessmod_latest_version.txt fájlt hasonlítja össze helyben
// (a fájlt a telepítő vagy a felhasználó tölti le a GitHub release
// oldalról); fájl/internet nélkül csendben kihagyja az ellenőrzést.
static ConVar accessmod_update_check( "accessmod_update_check", "1", FCVAR_ARCHIVE,
	"Frissítésellenőrzés ki/be (csak bemondott értesítés, automatikus telepítés nincs)" );
static ConVar accessmod_target_range( "accessmod_target_range", "60", FCVAR_ARCHIVE,
	"Célpontkeresés hatótávolsága méterben" );
static ConVar accessmod_target_announce_hits( "accessmod_target_announce_hits", "1", FCVAR_ARCHIVE,
	"Találat bemondása a rögzített célponton ki/be" );
// Szkenner és odavezetés beállításai.
static ConVar accessmod_scan_range( "accessmod_scan_range", "40", FCVAR_ARCHIVE,
	"Szkenner hatótávolsága méterben" );
static ConVar accessmod_scan_clock( "accessmod_scan_clock", "1", FCVAR_ARCHIVE,
	"Szkenner: óralap szerinti irány bemondása ki/be" );
static ConVar accessmod_automission( "accessmod_automission", "0", FCVAR_ARCHIVE,
	"Automission mod ki/be (alapbol ki: kezi mod; G egyszeri megnyomasara vegigvezet a kuldetespontokon)" );
static ConVar accessmod_nav_progress_interval( "accessmod_nav_progress_interval", "15", FCVAR_ARCHIVE,
	"Odavezetés haladásbemondásának időköze másodpercben (0 = kikapcsolva)" );

// Alacsony életerő figyelmeztetés: küszöb átlépésekor bemondás,
// ismétlés csak jelentős további csökkenéskor (lásd health_monitor.h).
static ConVar accessmod_health_warnings( "accessmod_health_warnings", "1", FCVAR_ARCHIVE,
	"Alacsony életerő automatikus bemondása ki/be" );
static ConVar accessmod_health_warn_threshold( "accessmod_health_warn_threshold", "50", FCVAR_ARCHIVE,
	"Figyelmeztetési küszöb: ez alatt bemondja az alacsony életerőt" );
static ConVar accessmod_health_danger_threshold( "accessmod_health_danger_threshold", "30", FCVAR_ARCHIVE,
	"Veszélyküszöb: ez alatt erősebb figyelmeztetés" );
static ConVar accessmod_health_critical_threshold( "accessmod_health_critical_threshold", "15", FCVAR_ARCHIVE,
	"Kritikus küszöb: ez alatt kritikus figyelmeztetés" );
static ConVar accessmod_health_repeat_drop( "accessmod_health_repeat_drop", "10", FCVAR_ARCHIVE,
	"Ugyanazon a szinten ennyi HP további csökkenés után ismétel a figyelmeztetés" );

static int s_armor = -1;
static AccessModHealth::Monitor s_healthMonitor;
static bool s_initialized = false;
static std::string s_gameDir;
static AccessModMenu::Menu s_menu;
// Pályabetöltés figyelése: ha a menüből indított pálya nem töltődik
// be (pl. hiányzik a pályafájl), bemondjuk a hibát és újranyitjuk a
// menüt, hogy ne csend legyen. A logika motorfüggetlen
// (shared/map_load_watch.h).
static AccessModMapWatch::Watch s_mapWatch;

// Billentyűbeállítás állapota. A kiosztás logikája motorfüggetlen
// (shared/key_bindings.h); itt a rögzítés, érvényesítés és profilkezelés
// történik. A felhasználói profil a mod cfg mappájában él
// (accessmod_keys.cfg), induláskor az accessmod.cfg után töltődik be,
// így a felhasználó kiosztása felülírja az alapértelmezettet.
static AccessModKeys::Layout s_keys;
static AccessModKeys::RebindSession s_rebind;
static bool s_capturingKey = false;
static int s_captureStartTick = 0;
static std::vector<std::string> s_appliedKeys; // motorban érvényesített billentyűk

static void SpeakIfEnabled( const std::string &text, int prio = AccessModSpeechQueue::PRIO_STATUS, bool interrupt = false )
{
	if ( accessmod_speech_enabled.GetBool() )
		AccessModSpeech::Speak( text, prio, interrupt );
}

// Kliensparancs végrehajtása korlátozás nélkül. Az IVEngineClient::
// ClientCmd csak FCVAR_CLIENTCMD_CAN_EXECUTE jelölésű parancsokat
// enged végrehajtani; a map, load, quit, bind, unbind és exec nem
// ilyen, ezért azok ClientCmd-vel csendben elmaradtak (pl. az „Új
// játék" kiválasztása nem indította el a pályát). A
// ClientCmd_Unrestricted a parancspufferbe teszi a parancsot, mint a
// konzolba gépelt szöveg, FCVAR-ellenőrzés nélkül.
static void ExecClientCmd( const char *cmd, bool log = false )
{
	if ( !engine || !cmd || !cmd[0] )
		return;
	if ( log )
		AccessModLog::Write( "Kliensparancs vegrehajtasa: %s", cmd );
	engine->ClientCmd_Unrestricted( cmd );
}

// Szerverparancs küldése a helyes úton (0.9.4 gyökérok-javítás).
// A szerveroldali ConCommandok (accessmod_scan_request,
// accessmod_nav_path, accessmod_nav_mission, accessmod_target_scan,
// accessmod_obstacle_request, accessmod_diagnose_request) a
// szerver DLL-ben élnek. A kliens parancspufferébe tett
// (ClientCmd_Unrestricted) ismeretlen parancsot a motor
// kliensparancsként továbbítja a szervernek, amely
// FCVAR_CLIENTCMD_CAN_EXECUTE jelölés nélkül eldobhatja: így a
// szkenner válasza és az útvonal sosem érkezett meg, a V és a G
// csendben/pontatlanul működött. A helyes út az
// IVEngineClient::ServerCmd (cdll_int.h: "Forwards szCmdString to
// the server"), és a szerverparancsok mostantól
// FCVAR_CLIENTCMD_CAN_EXECUTE jelölést is kapnak.
static void ExecServerCmd( const char *cmd, bool log = false )
{
	if ( !engine || !cmd || !cmd[0] )
		return;
	if ( log )
		AccessModLog::Write( "Szerverparancs kuldese (ServerCmd): %s", cmd );
	engine->ServerCmd( cmd, true );
}

// --- Célpont-rögzítés és célzássegítés -------------------------------------
// T: célpont rögzítése / következő célpont, Shift+T: előző, U: elengedés,
// K: harcsegítség fokozatának váltása. A jelölteket a szerver küldi
// (AccessModTargets user message, accessmod_target_scan parancsra);
// a választás/prioritás motorfüggetlen logika (shared/targeting.h).
// A nézés fordítása képkockánként, engine->SetViewAngles hívással
// történik; a CUserCmd-alapú vezérlés a későbbi mérföldkő finomítása.
static AccessModTarget::Selector s_targetSelector;
static AccessModTarget::ReloadMonitor s_reloadMonitor;
static int s_pendingTargetCycle = 0; // +1 következő, -1 előző, 0 nincs
static float s_lastTargetScanTime = -10.0f;
// Darabolt user message összefűzés (0.9.7, 255 bájtos korlát).
static int s_targetChunkSeq = -1;
static int s_targetChunksExpected = 0;
static int s_targetChunksReceived = 0;
static std::vector<AccessModTarget::Candidate> s_targetChunkAccum;
static bool s_autoFireHeld = false;
static int s_lastGrenadeWarnId = -1;
static float s_lastGrenadeWarnTime = -100.0f;
static int s_lastZombineWarnId = -1;

static void StopAutoFire()
{
	if ( s_autoFireHeld )
	{
		s_autoFireHeld = false;
		if ( engine )
			ExecClientCmd( "-attack" );
	}
}

static void RequestTargetScan()
{
	if ( engine )
		ExecServerCmd( "accessmod_target_scan", true );
}

// Pillanatkép érkezett a szervertől: események bemondása, függőben lévő
// célpontléptetés végrehajtása.
static void __MsgFunc_AccessModTargets( bf_read &msg )
{
	int seq = msg.ReadByte();
	int chunkIdx = msg.ReadByte();
	int chunkCount = msg.ReadByte();
	int total = msg.ReadByte();
	int count = msg.ReadByte();
	if ( seq != s_targetChunkSeq || chunkIdx == 0 )
	{
		s_targetChunkSeq = seq;
		s_targetChunksExpected = chunkCount;
		s_targetChunksReceived = 0;
		s_targetChunkAccum.clear();
	}
	++s_targetChunksReceived;
	std::vector<AccessModTarget::Candidate> &snapshot = s_targetChunkAccum;
	AccessModLog::Write( "Celpont darab fogadva: seq=%d darab=%d/%d ebben=%d osszes=%d",
		seq, chunkIdx + 1, chunkCount, count, total );
	const AccessModMissionStep *step = AccessModMission::CurrentStep();
	for ( int i = 0; i < count; ++i )
	{
		AccessModTarget::Candidate cand;
		cand.id = msg.ReadShort();
		char className[128];
		char entityName[256];
		msg.ReadString( className, sizeof( className ) );
		msg.ReadString( entityName, sizeof( entityName ) );
		cand.className = className;
		cand.entityName = entityName;
		cand.health = msg.ReadShort();
		cand.maxHealth = msg.ReadShort();
		int flags = msg.ReadByte();
		cand.hostile = ( flags & 1 ) != 0;
		cand.friendly = ( flags & 2 ) != 0;
		cand.attacking = ( flags & 4 ) != 0;
		cand.visible = ( flags & 8 ) != 0;
		cand.distanceMeters = msg.ReadFloat();
		cand.bearingDeg = msg.ReadFloat();
		cand.pos[0] = msg.ReadFloat();
		cand.pos[1] = msg.ReadFloat();
		cand.pos[2] = msg.ReadFloat();
		if ( step && ( ( !step->targetClass.empty() &&
				step->targetClass == cand.className ) ||
			( !step->targetName.empty() &&
				step->targetName == cand.entityName ) ) )
			cand.missionObjective = true;
		if ( cand.distanceMeters <= accessmod_target_range.GetFloat() )
			snapshot.push_back( cand );
	}

	if ( s_targetChunksReceived < s_targetChunksExpected )
		return; // még jönnek darabok
	// Zombine/gránát azonnali figyelmeztetés (Episode One): a gránát
	// nem célpont, de életveszély; egyszer szólunk entitásonként.
	{
		float warnNow = gpGlobals ? gpGlobals->curtime : 0.0f;
		for ( size_t i = 0; i < snapshot.size(); ++i )
		{
			const AccessModTarget::Candidate &c = snapshot[i];
			if ( c.className == "npc_grenade_frag" &&
				c.distanceMeters <= 15.0f &&
				( c.id != s_lastGrenadeWarnId ||
					warnNow - s_lastGrenadeWarnTime > 4.0f ) )
			{
				s_lastGrenadeWarnId = c.id;
				s_lastGrenadeWarnTime = warnNow;
				char buf[256];
				snprintf( buf, sizeof( buf ),
					"Vigyázz, élő gránát! %d méter, %s. Hátrálj azonnal, vagy húzd el a gravitációs fegyver jobb gombjával!",
					(int)( c.distanceMeters + 0.5f ),
					AccessModTarget::DirectionHu( c.bearingDeg ).c_str() );
				SpeakIfEnabled( buf,
					AccessModSpeechQueue::PRIO_RESPONSE, true );
				AccessModLog::Write( "Granat figyelmeztetes: id=%d tav=%.1f", c.id, c.distanceMeters );
			}
			if ( c.className == "npc_zombine" && c.health > 0 &&
				c.distanceMeters <= 20.0f && c.id != s_lastZombineWarnId )
			{
				s_lastZombineWarnId = c.id;
				char buf[256];
				snprintf( buf, sizeof( buf ),
					"Zombine közeledik: %d méter, %s. Gránátot vehet elő és rád rohanhat. T célpont, K harcsegítség.",
					(int)( c.distanceMeters + 0.5f ),
					AccessModTarget::DirectionHu( c.bearingDeg ).c_str() );
				SpeakIfEnabled( buf,
					AccessModSpeechQueue::PRIO_RESPONSE, true );
			}
		}
	}
	AccessModTarget::Events ev = s_targetSelector.Update( snapshot );
	if ( ev.killed )
	{
		StopAutoFire();
		SpeakIfEnabled( "Célpont meghalt: " + ev.nameHu + ".",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Celpont meghalt: %s", ev.nameHu.c_str() );
	}
	else if ( ev.lost )
	{
		StopAutoFire();
		SpeakIfEnabled( "Célpont elveszett: " + ev.nameHu + ".",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Celpont elveszett: %s", ev.nameHu.c_str() );
	}
	else if ( ev.hit && accessmod_target_announce_hits.GetBool() )
	{
		char buf[256];
		snprintf( buf, sizeof( buf ), "Találat: %s, életerő %d.",
			ev.nameHu.c_str(), ev.health );
		SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_STATUS, false );
	}

	if ( s_pendingTargetCycle != 0 )
	{
		int dir = s_pendingTargetCycle;
		s_pendingTargetCycle = 0;
		SpeakIfEnabled( s_targetSelector.Cycle( dir ),
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
}

// Szögkülönbség -180..180 tartományban.
static float AccessModAngleDiff( float target, float current )
{
	float d = target - current;
	while ( d > 180.0f ) d -= 360.0f;
	while ( d < -180.0f ) d += 360.0f;
	return d;
}

// Képkockánkénti célzás: pillanatkép-frissítés rögzített célpontnál,
// nézés fordítása a mód szerint, automatikus tüzelés és újratöltés-jelzés.
static void UpdateTargeting()
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer || !engine )
	{
		StopAutoFire();
		return;
	}
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;
	const AccessModMissionStep *curStep = AccessModMission::CurrentStep();
	bool combatWatch = curStep && ( curStep->combat || curStep->action == "combat" ||
		curStep->targetClass == "npc_zombine" );
	if ( ( s_targetSelector.HasTarget() || combatWatch ) &&
		now - s_lastTargetScanTime >= ( combatWatch ? 0.5f : 0.25f ) )
	{
		s_lastTargetScanTime = now;
		RequestTargetScan();
	}

	const AccessModTarget::Candidate *cand = s_targetSelector.Current();
	C_BaseCombatWeapon *pWeapon = pPlayer->GetActiveWeapon();
	int clip = pWeapon ? pWeapon->Clip1() : -1;
	bool reloading = pWeapon ? pWeapon->m_bInReload : false;

	AccessModTarget::ReloadMonitor::Event rev =
		s_reloadMonitor.Update( cand != NULL, clip, reloading );
	if ( rev == AccessModTarget::ReloadMonitor::EVENT_EMPTY )
		SpeakIfEnabled( "Tár üres, újratöltés kell (R billentyű).",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	else if ( rev == AccessModTarget::ReloadMonitor::EVENT_RELOADING )
		SpeakIfEnabled( "Újratöltés folyamatban.",
			AccessModSpeechQueue::PRIO_STATUS, false );
	else if ( rev == AccessModTarget::ReloadMonitor::EVENT_READY )
		SpeakIfEnabled( "Fegyver újratöltve, kész a tüzelésre.",
			AccessModSpeechQueue::PRIO_STATUS, false );

	if ( !cand )
	{
		StopAutoFire();
		return;
	}

	// Kívánt nézési irány a célpont testközepére.
	Vector eye = pPlayer->EyePosition();
	Vector delta( cand->pos[0] - eye.x, cand->pos[1] - eye.y,
		cand->pos[2] - eye.z );
	float yaw = atan2f( delta.y, delta.x ) * 180.0f / 3.14159265f;
	float horiz = sqrtf( delta.x * delta.x + delta.y * delta.y );
	float pitch = -atan2f( delta.z, horiz ) * 180.0f / 3.14159265f;

	QAngle view;
	engine->GetViewAngles( view );
	float yawErr = AccessModAngleDiff( yaw, view.y );
	float pitchErr = AccessModAngleDiff( pitch, view.x );
	float angleErr = sqrtf( yawErr * yawErr + pitchErr * pitchErr );

	AccessModTarget::AimDecision decision = AccessModTarget::DecideAim(
		accessmod_combat_assist.GetInt(), accessmod_combat_auto_fire.GetBool(),
		true, cand->visible, angleErr, clip, reloading );

	if ( decision.turnStrength > 0.0f )
	{
		// Rásegítésnél simított, teljes automatikusnál azonnali ráállás.
		float k = decision.turnStrength >= 1.0f ? 1.0f : 0.35f;
		view.y += yawErr * k;
		view.x += pitchErr * k;
		engine->SetViewAngles( view );
	}

	if ( decision.fire && !s_autoFireHeld )
	{
		s_autoFireHeld = true;
		ExecClientCmd( "+attack" );
	}
	else if ( !decision.fire )
	{
		StopAutoFire();
	}
}

// Páncélérték követése a Battery user message alapján.
static void __MsgFunc_AccessModBattery( bf_read &msg )
{
	s_armor = msg.ReadShort();
}

// Átvezető jelenet eseménye a szerverről (logic_choreographed_scene
// indulás/vége/beszédsor). A bemondásról a jelenetútmutató dönt a
// jelenetadatbázis és az accessmod_scene_* beállítások alapján.
static void __MsgFunc_AccessModScene( bf_read &msg )
{
	int type = msg.ReadByte();
	char entityName[256];
	char sceneFile[512];
	char className[128];
	char actorClass[128];
	char actorName[256];
	char soundName[512];
	msg.ReadString( entityName, sizeof( entityName ) );
	msg.ReadString( sceneFile, sizeof( sceneFile ) );
	msg.ReadString( className, sizeof( className ) );
	msg.ReadString( actorClass, sizeof( actorClass ) );
	msg.ReadString( actorName, sizeof( actorName ) );
	msg.ReadString( soundName, sizeof( soundName ) );
	bool canceled = msg.ReadByte() != 0;
	AccessModSceneGuide::HandleEvent( type, entityName, sceneFile, className,
		actorClass, actorName, soundName, canceled );
}

static const char *WeaponNameHu( const char *pClass )
{
	if ( !pClass ) return "nincs fegyver";
	if ( !strcmp( pClass, "weapon_crowbar" ) ) return "feszítővas";
	if ( !strcmp( pClass, "weapon_physcannon" ) ) return "gravitációs fegyver";
	if ( !strcmp( pClass, "weapon_pistol" ) ) return "pisztoly";
	if ( !strcmp( pClass, "weapon_357" ) ) return "magnum";
	if ( !strcmp( pClass, "weapon_smg1" ) ) return "géppisztoly";
	if ( !strcmp( pClass, "weapon_ar2" ) ) return "impulzusfegyver";
	if ( !strcmp( pClass, "weapon_shotgun" ) ) return "sörétes puska";
	if ( !strcmp( pClass, "weapon_crossbow" ) ) return "számszeríj";
	if ( !strcmp( pClass, "weapon_frag" ) ) return "gránát";
	if ( !strcmp( pClass, "weapon_rpg" ) ) return "rakétavető";
	if ( !strcmp( pClass, "weapon_bugbait" ) ) return "feromoncsali";
	return pClass;
}

static void AnnounceStatus()
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter. Indíts új játékot vagy tölts be mentést.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	char buf[512];
	C_BaseCombatWeapon *pWeapon = pPlayer->GetActiveWeapon();
	if ( pWeapon )
	{
		int clip = pWeapon->Clip1();
		if ( clip >= 0 )
			snprintf( buf, sizeof( buf ), "Életerő: %d. Páncél: %d. Fegyver: %s, tárban %d lőszer.",
				pPlayer->GetHealth(), s_armor < 0 ? 0 : s_armor, WeaponNameHu( pWeapon->GetClassname() ), clip );
		else
			snprintf( buf, sizeof( buf ), "Életerő: %d. Páncél: %d. Fegyver: %s.",
				pPlayer->GetHealth(), s_armor < 0 ? 0 : s_armor, WeaponNameHu( pWeapon->GetClassname() ) );
	}
	else
	{
		snprintf( buf, sizeof( buf ), "Életerő: %d. Páncél: %d. Nincs fegyver a kezedben.",
			pPlayer->GetHealth(), s_armor < 0 ? 0 : s_armor );
	}
	SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_RESPONSE, true );
}

// Gyors életerő-bemondás (alapértelmezetten a H billentyű).
static void AnnounceHealth()
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter. Indíts új játékot vagy tölts be mentést.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	char buf[256];
	snprintf( buf, sizeof( buf ), "Életerő: %d, páncél: %d.",
		pPlayer->GetHealth(), s_armor < 0 ? 0 : s_armor );
	SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_RESPONSE, true );
}

// Alacsony életerő figyelése képkockánként; az állapotgép gondoskodik
// róla, hogy csak küszöbátlépéskor és jelentős csökkenéskor szóljon.
static void UpdateHealthWarnings()
{
	if ( !accessmod_health_warnings.GetBool() )
		return;
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	s_healthMonitor.Configure(
		accessmod_health_warn_threshold.GetInt(),
		accessmod_health_danger_threshold.GetInt(),
		accessmod_health_critical_threshold.GetInt(),
		accessmod_health_repeat_drop.GetInt() );

	int health = pPlayer->GetHealth();
	AccessModHealth::Event ev = s_healthMonitor.Update( health );
	if ( ev == AccessModHealth::EVENT_NONE )
		return;

	int armor = s_armor < 0 ? 0 : s_armor;
	char buf[256];
	if ( ev == AccessModHealth::EVENT_CRITICAL )
	{
		snprintf( buf, sizeof( buf ), "Kritikus életerő: %d! Páncél: %d. Keress gyógyítást vagy fedezéket!",
			health, armor );
		SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_CRITICAL, true );
	}
	else if ( ev == AccessModHealth::EVENT_DANGER )
	{
		snprintf( buf, sizeof( buf ), "Veszély: életerő %d, páncél %d.", health, armor );
		SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_CRITICAL, true );
	}
	else
	{
		snprintf( buf, sizeof( buf ), "Figyelem: életerő alacsony, %d. Páncél: %d.", health, armor );
		SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_STATUS, false );
	}
	AccessModLog::Write( "Eletero figyelmeztetes: szint=%d hp=%d pancel=%d", (int)ev, health, armor );
}

// --- Verzió és frissítésellenőrzés -----------------------------------------
static std::string s_notifiedUpdateVersion;

static std::string ModFilePath( const std::string &relative )
{
	std::string path = s_gameDir;
	if ( !path.empty() && path[path.size() - 1] != '\\' && path[path.size() - 1] != '/' )
		path += "\\";
	path += relative;
	return path;
}

static bool ReadModTextFile( const std::string &relative, std::string &out )
{
	FILE *f = fopen( ModFilePath( relative ).c_str(), "rb" );
	if ( !f )
		return false;
	char buf[4096];
	size_t n;
	out.clear();
	while ( ( n = fread( buf, 1, sizeof( buf ), f ) ) > 0 )
		out.append( buf, n );
	fclose( f );
	return true;
}

// Helyi összehasonlítás a letöltött verziófájllal. announceUpToDate:
// kézi ellenőrzésnél azt is bemondjuk, ha naprakész a mod; induláskori
// automatikus ellenőrzésnél csak új verzió esetén szólunk.
static void CheckForUpdate( bool announceUpToDate )
{
	std::string text;
	ReadModTextFile( "cfg\\accessmod_latest_version.txt", text );
	AccessModVersion::UpdateResult r = AccessModVersion::DecideUpdate(
		accessmod_update_check.GetBool(), AccessModVersion::Current(),
		text, s_notifiedUpdateVersion );
	AccessModLog::Write( "Frissitesellenorzes: dontes=%d, legfrissebb=%s, futo=%s",
		(int)r.decision, r.latestVersion.c_str(), AccessModVersion::Current() );
	if ( r.decision == AccessModVersion::UPDATE_AVAILABLE && !r.messageHu.empty() )
	{
		s_notifiedUpdateVersion = r.latestVersion;
		SpeakIfEnabled( r.messageHu, AccessModSpeechQueue::PRIO_STATUS, false );
	}
	else if ( announceUpToDate )
	{
		if ( r.decision == AccessModVersion::UPDATE_DISABLED )
			SpeakIfEnabled( AccessModVersion::AnnounceText() +
				" A frissítésellenőrzés ki van kapcsolva (accessmod_update_check 0).",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
		else if ( r.decision == AccessModVersion::UPDATE_NO_DATA )
			SpeakIfEnabled( AccessModVersion::AnnounceText() +
				" Frissítésellenőrzéshez töltsd le az accessmod_latest_version.txt "
				"fájlt a GitHub release oldalról a mod cfg mappájába, vagy nézd meg "
				"a release oldalt a README frissítési fejezete alapján.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
		else
			SpeakIfEnabled( AccessModVersion::AnnounceText() +
				" Ez a legfrissebb ismert verzió.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
}

static void AnnounceVersion()
{
	SpeakIfEnabled( AccessModVersion::AnnounceText(),
		AccessModSpeechQueue::PRIO_RESPONSE, true );
}

// --- Konzolparancsok --------------------------------------------------------
static void CC_Status() { AnnounceStatus(); }
static ConCommand accessmod_status( "accessmod_status", CC_Status, "Életerő, páncél és fegyver bemondása" );

static void CC_Health() { AnnounceHealth(); }
static ConCommand accessmod_health( "accessmod_health", CC_Health, "Életerő és páncél gyors bemondása" );

static void CC_Objective() { AccessModMission::AnnounceCurrent( true ); }
static ConCommand accessmod_objective( "accessmod_objective", CC_Objective, "Aktuális feladat és instrukció bemondása" );

static void CC_Hint() { AccessModMission::AnnounceHint(); }
static ConCommand accessmod_hint( "accessmod_hint", CC_Hint, "Fokozatos segítség az aktuális feladathoz" );

static std::string s_currentMap;

// Teszt-ugrás a következő pályára (Shift+F12 vagy menü): egyértelműen
// tesztfunkció, hogy a jelenetfelismerés és a későbbi szakaszok akkor
// is tesztelhetők legyenek, ha az odavezetés egy szakaszon elakad.
static void TestJumpNextMap()
{
	std::string next = AccessModCampaign::NextTestMap( s_currentMap );
	if ( next.empty() )
	{
		SpeakIfEnabled( "Teszt-ugrás: ez az utolsó ismert pálya, nincs következő.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	SpeakIfEnabled( "Teszt-ugrás a következő pályára: " + next +
		". Ez tesztfunkció, nem a normál játékmenet része. Betöltés folyamatban.",
		AccessModSpeechQueue::PRIO_RESPONSE, true );
	AccessModLog::Write( "Teszt-ugras: %s -> %s",
		s_currentMap.c_str(), next.c_str() );
	char cmd[256];
	snprintf( cmd, sizeof( cmd ), "map %s", next.c_str() );
	ExecClientCmd( cmd, true );
}
static void CC_TestNextMap() { TestJumpNextMap(); }
static ConCommand accessmod_test_next_map( "accessmod_test_next_map",
	CC_TestNextMap, "Teszt: ugrás a következő pályára" );

static void CC_ObjectiveNext()
{
	bool shift = g_pInputSystem &&
		( g_pInputSystem->IsButtonDown( KEY_LSHIFT ) ||
		  g_pInputSystem->IsButtonDown( KEY_RSHIFT ) );
	if ( shift )
		TestJumpNextMap();
	else
		AccessModMission::NextStep( true );
}
static ConCommand accessmod_objective_next( "accessmod_objective_next", CC_ObjectiveNext, "Következő küldetéslépés (kézi)" );

static void CC_ObjectivePrev() { AccessModMission::PrevStep(); }
static ConCommand accessmod_objective_prev( "accessmod_objective_prev", CC_ObjectivePrev, "Előző küldetéslépés" );

static void CC_SpeechStop() { AccessModSpeech::Stop(); }
static ConCommand accessmod_speech_stop( "accessmod_speech_stop", CC_SpeechStop, "Beszéd megszakítása" );

static void CC_SpeechRepeat() { AccessModSpeech::RepeatLast(); }
static ConCommand accessmod_speech_repeat( "accessmod_speech_repeat", CC_SpeechRepeat, "Utolsó üzenet megismétlése" );

static void CC_HistoryPrev() { AccessModSpeech::HistoryStep( -1 ); }
static ConCommand accessmod_history_prev( "accessmod_history_prev", CC_HistoryPrev, "Korábbi üzenet az üzenettörténetben" );

static void CC_HistoryNext() { AccessModSpeech::HistoryStep( 1 ); }
static ConCommand accessmod_history_next( "accessmod_history_next", CC_HistoryNext, "Későbbi üzenet az üzenettörténetben" );

static void CC_Version() { AnnounceVersion(); }
static ConCommand accessmod_version( "accessmod_version", CC_Version,
	"AccessMod verziószám bemondása" );

static void CC_UpdateCheck() { CheckForUpdate( true ); }
static ConCommand accessmod_update_check_now( "accessmod_update_check_now", CC_UpdateCheck,
	"Frissítésellenőrzés most (csak értesítés, automatikus telepítés nincs)" );

static void CC_TestSpeech()
{
	SpeakIfEnabled( "AccessMod beszédteszt. Ha ezt hallod, a képernyőolvasó kapcsolata működik.",
		AccessModSpeechQueue::PRIO_RESPONSE, true );
}
static ConCommand accessmod_test_speech( "accessmod_test_speech", CC_TestSpeech, "Beszédteszt" );

// Célpont rögzítése / következő célpont (T). Shift+T: előző célpont.
// A tényleges választás a szerver pillanatképének megérkezésekor történik.
static void RequestTargetCycle( int direction )
{
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter. Indíts új játékot vagy tölts be mentést.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	s_pendingTargetCycle = direction;
	s_lastTargetScanTime = gpGlobals ? gpGlobals->curtime : 0.0f;
	RequestTargetScan();
}

static void CC_Target()
{
	bool shift = g_pInputSystem &&
		( g_pInputSystem->IsButtonDown( KEY_LSHIFT ) ||
		  g_pInputSystem->IsButtonDown( KEY_RSHIFT ) );
	RequestTargetCycle( shift ? -1 : 1 );
}
static ConCommand accessmod_target( "accessmod_target", CC_Target,
	"Célpont rögzítése / következő célpont (Shift+parancs: előző)" );

static void CC_TargetNext() { RequestTargetCycle( 1 ); }
static ConCommand accessmod_target_next( "accessmod_target_next", CC_TargetNext,
	"Következő célpont rögzítése" );

static void CC_TargetPrev() { RequestTargetCycle( -1 ); }
static ConCommand accessmod_target_prev( "accessmod_target_prev", CC_TargetPrev,
	"Előző célpont rögzítése" );

static void CC_TargetRelease()
{
	StopAutoFire();
	s_pendingTargetCycle = 0;
	SpeakIfEnabled( s_targetSelector.Release(),
		AccessModSpeechQueue::PRIO_RESPONSE, true );
}
static ConCommand accessmod_target_release( "accessmod_target_release", CC_TargetRelease,
	"Célpont elengedése" );

// Harcsegítség fokozatának váltása (K), bemondva.
static void AnnounceCombatMode()
{
	int level = accessmod_combat_assist.GetInt();
	char buf[320];
	snprintf( buf, sizeof( buf ), "Harcsegítség foka: %d, %s.%s",
		level, AccessModTarget::ModeNameHu( level ).c_str(),
		level >= 2 && !accessmod_combat_auto_fire.GetBool()
			? " Az automatikus tüzelés külön kapcsolója kikapcsolva van." : "" );
	SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_RESPONSE, true );
}

static void CC_CombatMode()
{
	int level = ( accessmod_combat_assist.GetInt() + 1 ) % 4;
	accessmod_combat_assist.SetValue( level );
	if ( level < 2 )
		StopAutoFire();
	AnnounceCombatMode();
}
static ConCommand accessmod_combat_mode( "accessmod_combat_mode", CC_CombatMode,
	"Harcsegítség fokozatának váltása (0 csak bemondás, 1 rásegítés, 2 automatikus célzás, 3 automatikus tűzharc)" );




// --- Objektumszkenner és automatikus odavezetés ----------------------------
// Szkenner: V = környezet áttekintése, Shift+V = következő objektum,
// N = kategóriaszűrő váltása. Odavezetés: G = indítás/leállítás az
// aktuális küldetéslépés céljához (vagy a szkennerben kiválasztott
// objektumhoz, ha a lépéshez nincs célpont). A pillanatképet és az
// útvonalat a szerver küldi (AccessModScan / AccessModNavPath user
// message); a kategorizálás, bemondás, A* és mozgásállapotgép
// motorfüggetlen logika (shared/scanner.h, shared/navigation.h).
//
// Mozgásvégrehajtás váz szinten: nézés SetViewAngles-szal, mozgás
// +forward/+moveleft/+moveright/+jump/+use konzolparancsokkal, mint a
// célzásnál. A végleges megoldás CreateMove hook és CUserCmd-írás lesz
// (PLAN.md 6.2); akkor csak ez a végrehajtó réteg cserélődik.
static AccessModScan::Scanner s_scanner;
static int s_pendingScanAction = -1; // -1 nincs függő kérés // 1 áttekintés, 2 következő, 3 előző,
static float s_scanRequestTime = -100.0f; // szerverválasz watchdog (0.9.5)
static bool s_useKeyWasDown = false; // E ajtóhasználat-bemondás (0.9.5)
static float s_useCheckAt = -100.0f;
// 4 odavezetés a küldetéscélhoz a pillanatkép alapján
static AccessModNav::Controller s_nav;
// Mozgásállapot a CreateMove hooknak (0.9.3): a navigáció és az
// akciósegítség ezt állítja képkockánként, AccessMod_CreateMove
// írja rá a CUserCmd-re. A korábbi +forward konzolparancsos út nem
// indította el megbízhatóan a karaktert.
static AccessModMove::State s_move;
static float s_navUseSince = -100.0f;
static float s_moveLastLog = 0.0f;
// Kovetes-mod (pl. Alyx): a cel mozog, ezert idonkent ujratervezunk.
static bool s_navFollow = false;
static std::string s_navFollowClass;
static float s_navFollowLastCheck = 0.0f;
static bool s_navFollowWaitingAnnounced = false;
static float s_navLastLog = 0.0f;
static float s_navLastFrameTime = 0.0f;
static std::string s_navStepId; // melyik kuldeteslepeshez indult az odavezetes
static AccessModAction::Runner s_actionRunner;
static std::string s_actionStepId; // melyik lepeshez indult a kezi akciosor (0.12.0)
static float s_actionPhaseStarted = 0.0f;
static bool s_actionUseSent = false;
// Akadály-bemondás állapota (0.9.2).
static float s_obstacleLastAuto = -100.0f;
static float s_obstacleLastCollision = -100.0f;
static std::string s_obstacleLastAutoText;
static float s_obstacleLastAutoSpeak = -100.0f;
static AccessModNav::Vec3 s_obstacleAnchorPos;
static float s_obstacleAnchorTime = 0.0f;
static bool s_obstacleAnchorValid = false;
// Szkennerben kiválasztott objektum (Shift+V): G odavezet hozzá,
// B akciót hajt végre rajta. V áttekintés törli a kiválasztást,
// ilyenkor G/B újra a küldetéscélt használja.
static int s_selectedScanId = -1;
static float s_followLastAnnounce = -100.0f;
// Szerver útvonalválaszára várakozás (watchdog): ha a
// accessmod_nav_mission válasza 3 mp-en belül nem érkezik meg,
// kliensoldali célkereséssel folytatjuk, vagy pontos okot mondunk.
static bool s_pendingMissionNav = false;
static float s_pendingMissionNavSince = 0.0f;
static std::string s_pendingMissionTargetClass;
static std::string s_pendingMissionTargetName;
static std::string s_pendingMissionAction;
static bool s_actionNavFollow = false; // B akciósor odavezetése követés-e
static int s_lastScanRawCount = 0;
// Automission (0.9.6): kapcsolható, alapból ki. G indítja/leállítja,
// lépésenként a B akciósorát futtatja, jelenet alatt szünetel,
// harcban átadja az irányítást. Kézi mód változatlanul működik.
static AccessModAutoMission::Controller s_autoMission;
static bool s_autoMissionPendingStart = false;
static bool s_autoMissionStepActive = false;
static float s_autoMissionStartDelay = 0.0f;
static float s_autoMissionLastUpdate = 0.0f;
static std::string s_autoMissionStepId;
// O/I válasz-watchdog: a kézi lekérdezés se maradjon csendben.
static float s_obstacleRequestTime = -100.0f;
static float s_diagnoseRequestTime = -100.0f;
static int s_lastScanObjectCount = 0;
static int s_scanChunkSeq = -1;
static int s_scanChunksExpected = 0;
static int s_scanChunksReceived = 0;
static int s_scanChunkTotal = 0;
static int s_scanChunkRaw = 0;
static std::vector<AccessModScan::Object> s_scanChunkAccum;
static int s_lastScanChunks = 0;
static float s_lastScanResponseTime = -100.0f;
static int s_navChunkSeq = -1;
static int s_navChunksExpected = 0;
static int s_navChunksReceived = 0;
static std::vector<AccessModNav::Waypoint> s_navChunkAccum;
static std::string s_navChunkDetail;
static std::string s_navChunkGoalName;
static int s_navChunkSource = 0;
static AccessModNav::Vec3 s_navChunkGoal;

static void StopNavMovement()
{
	if ( s_move.Any() )
		AccessModLog::Write( "Mozgas leallitva (CreateMove allapot torolve)." );
	s_move.Clear();
}

// CreateMove hook (patch: CInput::CreateMove vége, a verified
// másolat előtt). Közvetlenül a CUserCmd mezőit írjuk: gombok,
// forwardmove/sidemove, nézési irány. Csak aktív navigáció/akció
// alatt nyúlunk hozzá, kézi játékot nem írunk felül.
void AccessMod_CreateMove( CUserCmd *cmd )
{
	if ( !cmd || !s_move.Any() )
		return;
	int buttons = cmd->buttons;
	float fwd = cmd->forwardmove;
	float side = cmd->sidemove;
	if ( AccessModMove::Apply( s_move, buttons, fwd, side ) )
	{
		cmd->buttons = buttons;
		cmd->forwardmove = fwd;
		cmd->sidemove = side;
	}
	if ( s_move.hasDesiredYaw )
		cmd->viewangles.y = s_move.desiredYawDeg;
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;
	if ( now - s_moveLastLog >= 2.0f )
	{
		s_moveLastLog = now;
		AccessModLog::Write(
			"CreateMove mozgas: elore=%d bal=%d jobb=%d ugras=%d "
			"hasznalat=%d lassu=%d gombok=%d forwardmove=%.0f sidemove=%.0f",
			s_move.forward ? 1 : 0, s_move.strafeLeft ? 1 : 0,
			s_move.strafeRight ? 1 : 0, s_move.jump ? 1 : 0,
			s_move.use ? 1 : 0, s_move.walk ? 1 : 0,
			cmd->buttons, cmd->forwardmove, cmd->sidemove );
	}
}

static void RequestScan( int pendingAction ); // lent, kliens-szkennerrel

static void StartNavTo( const AccessModNav::Vec3 &goalPos,
	const std::string &goalNameHu, bool quiet = false )
{
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;
	StopNavMovement();
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	AccessModNav::Vec3 playerPos;
	if ( pPlayer )
	{
		Vector o = pPlayer->GetAbsOrigin();
		playerPos = AccessModNav::Vec3( o.x, o.y, o.z );
	}
	std::string beginMsg = s_nav.BeginPlanning( goalPos, goalNameHu, now,
		pPlayer ? &playerPos : NULL, quiet );
	if ( !beginMsg.empty() )
		SpeakIfEnabled( beginMsg,
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	char cmd[256];
	snprintf( cmd, sizeof( cmd ), "accessmod_nav_path %.1f %.1f %.1f",
		goalPos.x, goalPos.y, goalPos.z );
	ExecServerCmd( cmd, true );
	AccessModLog::Write( "Odavezetes inditas: cel=%s pozicio=%.0f %.0f %.0f",
		goalNameHu.c_str(), goalPos.x, goalPos.y, goalPos.z );
}

// Szerveroldali teljes pályás célfeloldás kérése (0.9.1): a
// target_name és a lépés-id is átmegy, a szerver rétegesen keres és
// bemondható indoklást küld vissza.
static void RequestMissionNav( const std::string &targetClass,
	const std::string &targetName, const std::string &action,
	const std::string &stepId )
{
	char cmd[512];
	snprintf( cmd, sizeof( cmd ), "accessmod_nav_mission %s %s %s %s",
		targetClass.empty() ? "-" : targetClass.c_str(),
		targetName.empty() ? "-" : targetName.c_str(),
		action.empty() ? "goto" : action.c_str(),
		stepId.empty() ? "-" : stepId.c_str() );
	s_pendingMissionNav = true;
	s_pendingMissionNavSince = gpGlobals ? gpGlobals->curtime : 0.0f;
	s_pendingMissionTargetClass = targetClass;
	s_pendingMissionTargetName = targetName;
	s_pendingMissionAction = action.empty() ? "goto" : action;
	ExecServerCmd( cmd, true );
}

static void StartActionPhase( float now );

// Kliensoldali szkenner-pillanatkép a kliens entitáslistából
// (0.9.4): V-re mindig legyen eredmény akkor is, ha a
// szerverválasz elakad. A hálózati osztálynevet és a modellnevet
// a szerveroldali osztálynévre képezzük le
// (AccessModScan::NormalizeClientClassName), így ugyanaz a
// magyar szótár és kategorizálás működik. Emberek (civilek,
// rendőrök, Alyx, Barney, Kleiner) mindig bekerülnek.
static std::vector<AccessModScan::Object> CollectClientScan(
	int &rawCount )
{
	// 0.9.5 SÚLYOS HIBA javítása: a 0.9.4 kliensoldali
	// entitáslista-gyűjtése (cl_entitylist, modellnév, világközép)
	// V megnyomásakor kilépést/összeomlást okozott a játékban.
	// A kliensoldali gyűjtést kikapcsoltuk: a szkenner kizárólag a
	// szerveroldali pillanatképet használja a javított ServerCmd
	// útvonalon. Ez a függvény szándékosan üres eredményt ad, hogy
	// a rá épülő tartalékágak bemondott hibával záruljanak, ne
	// összeomlással.
	rawCount = 0;
	static bool logged = false;
	if ( !logged )
	{
		logged = true;
		AccessModLog::Write(
			"Kliensoldali szkennergyujtes kikapcsolva (0.9.5 "
			"osszeomlas-javitas); szerveroldali szkenner hasznalata." );
	}
	return std::vector<AccessModScan::Object>();
}

// Pillanatkép feldolgozása (kliens- vagy szerverforrásból):
// action 1 áttekintés, 2/3 léptetés, 4 odavezetés küldetéscélhoz,
// 5 követés-frissítés, 0 csak frissítés bemondás nélkül.
static void ProcessScanSnapshot(
	const std::vector<AccessModScan::Object> &snapshot,
	int action, int rawCount, const char *sourceLabel )
{
	s_lastScanRawCount = rawCount;
	s_lastScanObjectCount = (int)snapshot.size();
	s_scanner.Configure( accessmod_scan_range.GetFloat(),
		accessmod_scan_clock.GetBool() );
	s_scanner.Update( snapshot );
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;
	int people = 0;
	for ( size_t i = 0; i < snapshot.size(); ++i )
		if ( AccessModScan::IsPersonClass( snapshot[i].className ) )
			++people;
	AccessModLog::Write(
		"Szkenner pillanatkep feldolgozva: forras=%s nyers_entitas=%d "
		"objektum=%d ember=%d action=%d",
		sourceLabel, rawCount, (int)snapshot.size(), people, action );
	if ( action == 1 )
	{
		s_selectedScanId = -1; // áttekintés törli a kiválasztást
		std::string reason;
		if ( snapshot.empty() )
		{
			char buf[384];
			snprintf( buf, sizeof( buf ),
				"Ok: nyers entitás a kliensen %d, bemondható "
				"objektum 0 a %.0f méteres hatótávolságban. "
				"Lehet, hogy még jelenet zajlik, vagy a karakter "
				"nincs játékban. Az I billentyű diagnosztikát mond.",
				rawCount, accessmod_scan_range.GetFloat() );
			reason = buf;
		}
		std::string text = s_scanner.OverviewHu( now, true, reason );
		SpeakIfEnabled( text, AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Szkenner attekintes: %s", text.c_str() );
	}
	else if ( action == 2 || action == 3 )
	{
		std::string text = s_scanner.Cycle( action == 2 ? 1 : -1 );
		const AccessModScan::Object *cur = s_scanner.Current();
		s_selectedScanId = cur ? cur->id : -1;
		SpeakIfEnabled( text, AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Szkenner kivalasztas: id=%d szoveg=%s",
			s_selectedScanId, text.c_str() );
	}
	else if ( action == 4 || action == 5 )
	{
		const AccessModScan::Object *objective = NULL;
		for ( size_t i = 0; i < snapshot.size(); ++i )
			if ( snapshot[i].missionObjective &&
				( !objective ||
				  snapshot[i].distanceMeters < objective->distanceMeters ) )
				objective = &snapshot[i];
		if ( objective )
		{
			std::string name = AccessModScan::NameHu( *objective );
			if ( action == 5 && objective->distanceMeters < 2.2f )
			{
				StopNavMovement();
				s_nav.Stop( false );
				if ( !s_navFollowWaitingAnnounced )
				{
					s_navFollowWaitingAnnounced = true;
					SpeakIfEnabled( name + " mellett vagy. Várok, amíg "
						"továbbindul, akkor követem.",
						AccessModSpeechQueue::PRIO_STATUS, false );
				}
				// B/automission követés: megérkezésnek számít, ha már
				// mellette állunk, különben az akciósor várakozna.
				if ( s_actionRunner.IsActive() &&
					s_actionRunner.WaitingNav() )
				{
					std::string msg = s_actionRunner.NavArrived( now );
					if ( !msg.empty() )
						SpeakIfEnabled( msg,
							AccessModSpeechQueue::PRIO_RESPONSE, false );
					StartActionPhase( now );
				}
			}
			else
			{
				if ( action == 5 )
				{
					s_navFollowWaitingAnnounced = false;
					// Követés közben helyzetbemondás: hol van Alyx
					// (vagy akit követünk), legfeljebb 8 mp-enként.
					if ( now - s_followLastAnnounce >= 8.0f )
					{
						s_followLastAnnounce = now;
						char buf[384];
						snprintf( buf, sizeof( buf ),
							"%s helyzete: %d méter, %s, %d óra irányban. "
							"Követem.",
							name.c_str(),
							(int)( objective->distanceMeters + 0.5f ),
							AccessModScan::DirectionHu(
								objective->bearingDeg ).c_str(),
							AccessModScan::ClockHour(
								objective->bearingDeg ) );
						SpeakIfEnabled( buf,
							AccessModSpeechQueue::PRIO_STATUS, false );
					}
				}
				s_nav.SetGoalRadiusMeters( s_navFollow ? 2.0f : 1.4f );
				StartNavTo( AccessModNav::Vec3( objective->pos[0],
					objective->pos[1], objective->pos[2] ), name,
					action == 5 );
			}
		}
		else if ( action == 4 )
		{
			const AccessModMissionStep *st =
				AccessModMission::CurrentStep();
			SpeakIfEnabled( "A küldetéscélt keresem a teljes pályán, "
				"útvonal tervezése.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			RequestMissionNav( st ? st->targetClass : "-",
				st ? st->targetName : "-",
				st ? st->action : "goto", st ? st->id : "-" );
		}
		else if ( action == 5 && now - s_followLastAnnounce >= 8.0f )
		{
			s_followLastAnnounce = now;
			SpeakIfEnabled(
				"Akit követned kell, most nem találom a közelben. "
				"Újra keresem; az I billentyű diagnosztikát mond.",
				AccessModSpeechQueue::PRIO_STATUS, false );
			AccessModLog::Write(
				"Kovetes: cel nem talalhato a pillanatkepben." );
		}
	}
}

// Szkenner kérése: azonnali kliensoldali eredmény (V sosem csendes),
// mellette szerverkérés a gazdagabb pillanatképért. A szerver
// válasza frissíti a listát a következő Shift+V léptetéshez, de
// üres szerverválasz nem törli a kliensoldali eredményt.
static void RequestScan( int pendingAction )
{
	// 0.9.5: csak szerveroldali szkenner. A V sosem okozhat
	// kilépést: ha a szerverválasz 3 mp-en belül nem érkezik meg,
	// a watchdog bemondott hibát ad (UpdateScanWatchdog).
	s_pendingScanAction = pendingAction;
	s_scanRequestTime = gpGlobals ? gpGlobals->curtime : 0.0f;
	AccessModLog::Write( "Szkenner keres a szervernek: action=%d",
		pendingAction );
	if ( pendingAction == 1 )
		SpeakIfEnabled( "Környezet vizsgálata folyamatban.",
			AccessModSpeechQueue::PRIO_STATUS, false );
	ExecServerCmd( "accessmod_scan_request", true );
}

static void UpdateScanWatchdog( float now )
{
	if ( s_pendingScanAction < 0 )
		return;
	if ( now - s_scanRequestTime < 3.0f )
		return;
	int action = s_pendingScanAction;
	s_pendingScanAction = -1;
	AccessModLog::Write(
		"Szkenner watchdog: szervervalasz nem erkezett 3 mp-en "
		"belul, action=%d", action );
	if ( action == 0 )
		SpeakIfEnabled(
			"A szkenner szűrője átváltott, de friss környezetadat "
			"nem érkezett a játéktól. Shift+V léptetéshez nyomd meg "
			"újra a V billentyűt, az I diagnosztikát mond.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	else if ( action == 1 || action == 2 || action == 3 )
		SpeakIfEnabled(
			"A szkenner nem kapott választ a játéktól. Lehet, hogy "
			"még jelenet zajlik, vagy a karakter nincs játékban. "
			"Próbáld újra a V billentyűt, az I diagnosztikát mond.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
}

static void __MsgFunc_AccessModScan( bf_read &msg )
{
	// Darabolt pillanatkép (0.9.7): fejléc seq/darab/darabszám/
	// összes objektum/ebben a darabban/nyers entitásszám.
	int seq = msg.ReadByte();
	int chunkIdx = msg.ReadByte();
	int chunkCount = msg.ReadByte();
	int total = msg.ReadByte();
	int count = msg.ReadByte();
	int rawCount = msg.ReadShort();
	if ( seq != s_scanChunkSeq || chunkIdx == 0 )
	{
		s_scanChunkSeq = seq;
		s_scanChunksExpected = chunkCount;
		s_scanChunksReceived = 0;
		s_scanChunkTotal = total;
		s_scanChunkRaw = rawCount;
		s_scanChunkAccum.clear();
	}
	++s_scanChunksReceived;
	s_lastScanResponseTime = gpGlobals ? gpGlobals->curtime : 0.0f;
	AccessModLog::Write(
		"Szkenner darab fogadva: seq=%d darab=%d/%d ebben=%d osszes=%d nyers=%d",
		seq, chunkIdx + 1, chunkCount, count, total, rawCount );
	const AccessModMissionStep *step = AccessModMission::CurrentStep();
	for ( int i = 0; i < count; ++i )
	{
		AccessModScan::Object o;
		o.id = msg.ReadShort();
		char className[128];
		char entityName[256];
		char modelName[256];
		msg.ReadString( className, sizeof( className ) );
		msg.ReadString( entityName, sizeof( entityName ) );
		msg.ReadString( modelName, sizeof( modelName ) );
		o.className = className;
		o.entityName = entityName;
		o.modelName = modelName;
		o.health = msg.ReadShort();
		o.maxHealth = msg.ReadShort();
		int flags = msg.ReadByte();
		o.hostile = ( flags & 1 ) != 0;
		o.friendly = ( flags & 2 ) != 0;
		o.attacking = ( flags & 4 ) != 0;
		o.visible = ( flags & 8 ) != 0;
		o.distanceMeters = msg.ReadFloat();
		o.bearingDeg = msg.ReadFloat();
		o.heightDiffMeters = msg.ReadFloat();
		o.pos[0] = msg.ReadFloat();
		o.pos[1] = msg.ReadFloat();
		o.pos[2] = msg.ReadFloat();
		if ( step && AccessModScan::MatchesMissionTarget( o,
			step->targetClass, step->targetName ) )
			o.missionObjective = true;
		s_scanChunkAccum.push_back( o );
	}
	if ( s_scanChunksReceived < s_scanChunksExpected )
		return; // még jönnek darabok, watchdog nem szól közbe
	s_lastScanChunks = s_scanChunksExpected;
	AccessModLog::Write(
		"Szkenner valasz a szervertol: %d objektum, %d darabban, nyers=%d",
		(int)s_scanChunkAccum.size(), s_scanChunksExpected,
		s_scanChunkRaw );
	int action = s_pendingScanAction;
	s_pendingScanAction = -1;
	ProcessScanSnapshot( s_scanChunkAccum, action, s_scanChunkRaw,
		"szerver" );
}

static void __MsgFunc_AccessModNavPath( bf_read &msg )
{
	// Darabolt útvonalüzenet (0.9.7).
	int seq = msg.ReadByte();
	int chunkIdx = msg.ReadByte();
	int chunkCount = msg.ReadByte();
	int totalWaypoints = msg.ReadByte();
	int source = msg.ReadByte();
	AccessModNav::Vec3 goalPos;
	goalPos.x = msg.ReadFloat();
	goalPos.y = msg.ReadFloat();
	goalPos.z = msg.ReadFloat();
	char goalNamePart[256];
	msg.ReadString( goalNamePart, sizeof( goalNamePart ) );
	char detailPart[256];
	msg.ReadString( detailPart, sizeof( detailPart ) );
	int count = msg.ReadByte();
	if ( seq != s_navChunkSeq || chunkIdx == 0 )
	{
		s_navChunkSeq = seq;
		s_navChunksExpected = chunkCount;
		s_navChunksReceived = 0;
		s_navChunkAccum.clear();
		s_navChunkDetail.clear();
		s_navChunkGoalName = goalNamePart;
		s_navChunkSource = source;
		s_navChunkGoal = goalPos;
	}
	++s_navChunksReceived;
	s_navChunkDetail += detailPart;
	AccessModLog::Write(
		"Utvonal darab fogadva: seq=%d darab=%d/%d utpont_ebben=%d osszes=%d forras=%d",
		seq, chunkIdx + 1, chunkCount, count, totalWaypoints, source );
	for ( int i = 0; i < count; ++i )
	{
		AccessModNav::Waypoint wp;
		wp.pos.x = msg.ReadFloat();
		wp.pos.y = msg.ReadFloat();
		wp.pos.z = msg.ReadFloat();
		wp.kind = msg.ReadByte();
		s_navChunkAccum.push_back( wp );
	}
	if ( s_navChunksReceived < s_navChunksExpected )
		return;
	std::vector<AccessModNav::Waypoint> path = s_navChunkAccum;
	goalPos = s_navChunkGoal;
	source = s_navChunkSource;
	std::string goalNameStr = s_navChunkGoalName;
	std::string detailStr = s_navChunkDetail;
	const char *goalName = goalNameStr.c_str();
	const char *detail = detailStr.c_str();
	count = (int)path.size();
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	AccessModNav::Vec3 playerPos;
	if ( pPlayer )
	{
		Vector o = pPlayer->GetAbsOrigin();
		playerPos = AccessModNav::Vec3( o.x, o.y, o.z );
	}
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;
	if ( source == 0 || source == 1 || source == 2 )
	{
		s_pendingMissionNav = false;
		AccessModLog::Write(
			"Odavezetes valasz a szervertol: forras=%d utpont=%d cel=%s",
			source, count, goalName );
	}
	if ( source == 4 )
	{
		s_obstacleRequestTime = -100.0f;
		// Akadály-bemondás. Automatikus szövegnél spamvédelem:
		// ugyanaz 4 másodpercen belül nem ismétlődik.
		std::string text = detail;
		bool isAuto = text.find( "Akadály előtted:" ) == 0;
		if ( isAuto && text == s_obstacleLastAutoText &&
			now - s_obstacleLastAutoSpeak < 4.0f )
			return;
		if ( isAuto )
		{
			s_obstacleLastAutoText = text;
			s_obstacleLastAutoSpeak = now;
		}
		if ( !text.empty() )
			SpeakIfEnabled( text,
				isAuto ? AccessModSpeechQueue::PRIO_STATUS
					: AccessModSpeechQueue::PRIO_RESPONSE,
				!isAuto );
		AccessModLog::Write( "Akadaly bemondas: %s", detail );
		return;
	}
	if ( source == 3 )
	{
		s_diagnoseRequestTime = -100.0f;
		// Diagnosztika: csak bemondás, mozgás nem indul.
		SpeakIfEnabled( detail[0] ? detail
			: "Diagnosztika: nincs adat.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Diagnosztika: %s", detail );
		return;
	}
	if ( detail[0] )
		SpeakIfEnabled( detail, AccessModSpeechQueue::PRIO_STATUS, false );
	// Kuldetescel-feloldasnal a szerver mondja meg a celt: ilyenkor a
	// kliens meg nem tervezett, most inditjuk az odavezetest.
	if ( !s_nav.IsActive() )
	{
		if ( path.empty() )
		{
			if ( !detail[0] )
				SpeakIfEnabled( "Nem találtam elérhető célt ezen a pályán, "
					"ezért az odavezetés nem indul. Az I billentyű "
					"diagnosztikát mond, az F12 tovább lép a feladattal.",
					AccessModSpeechQueue::PRIO_RESPONSE, true );
			AccessModLog::Write( "Odavezetes: szerver nem talalt celt: %s",
				detail );
			if ( s_autoMission.Running() )
				s_autoMission.MarkFailed();
			if ( s_actionRunner.IsActive() && s_actionRunner.WaitingNav() )
			{
				std::string msg = s_actionRunner.NavFailed( now );
				if ( !msg.empty() )
					SpeakIfEnabled( msg,
						AccessModSpeechQueue::PRIO_RESPONSE, false );
				StartActionPhase( now );
			}
			return;
		}
		std::string name = goalName[0] ? goalName
			: "a következő feladat célja";
		s_nav.SetGoalRadiusMeters( s_navFollow ? 2.0f : 1.4f );
		std::string beginMsg = s_nav.BeginPlanning( goalPos, name, now,
			pPlayer ? &playerPos : NULL, false );
		if ( !beginMsg.empty() )
			SpeakIfEnabled( beginMsg,
				AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
	if ( path.empty() )
	{
		// 0.10.1: üres útvonal távoli célhoz = hiba, nem egyenes
		// vonalú vezetés zárt ajtón/falon át. Egyenes vezetés csak
		// közeli célhoz (10 méteren belül) marad tartaléknak.
		float goalMeters = AccessModNav::Dist( playerPos,
			s_nav.GoalPos() ) / 39.37f;
		if ( goalMeters > 10.0f )
		{
			AccessModLog::Write(
				"Odavezetes: nincs utvonal a tavoli celhoz, nem vezetek falon at." );
			SpeakIfEnabled(
				"Nem találtam járható útvonalat a célhoz, ezért nem "
				"vezetlek egyenes vonalban falon vagy zárt ajtón át. "
				"Lehet, hogy ajtó vagy jelenet nyitja ki az utat. "
				"Az O billentyű akadályt mond, a V a környezetet, "
				"a B akciósegítséget indít.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			if ( s_autoMission.Running() )
				s_autoMission.MarkFailed();
			if ( s_actionRunner.IsActive() && s_actionRunner.WaitingNav() )
			{
				std::string msg = s_actionRunner.NavFailed( now );
				if ( !msg.empty() )
					SpeakIfEnabled( msg,
						AccessModSpeechQueue::PRIO_RESPONSE, false );
				StartActionPhase( now );
			}
			return;
		}
		AccessModLog::Write(
			"Odavezetes: nincs waypoint-utvonal, egyenes vonalu vezetes kozeli celhoz." );
		path.push_back( AccessModNav::Waypoint( s_nav.GoalPos(),
			AccessModNav::WP_GOAL ) );
		SpeakIfEnabled(
			"Útvonal nem található a térkép pontjain át, közeli célhoz "
			"egyenes vonalban próbálok vezetni. Elakadáskor jelezni fogok.",
			AccessModSpeechQueue::PRIO_STATUS, false );
	}
	SpeakIfEnabled( s_nav.SetPath( path, now, playerPos, s_navFollow ),
		AccessModSpeechQueue::PRIO_RESPONSE, false );
	AccessModLog::Write( "Odavezetes utvonal fogadva: %d utpont forras=%d cel=%s",
		(int)path.size(), source, goalName );
}

// --- Kontextus-akciósegítség (B billentyű) -------------------------------
// Rész-lépések sorát hajtja végre bemondással: odavezetés, használat,
// ugrás ládára, leugrás, létra, megfogás. A sor szkriptelt a nyitó
// szakasz puzzle lépéseihez, egyébként általános (shared/action_assist.h).
static void StartActionPhase( float now )
{
	const AccessModAction::Phase *phase = s_actionRunner.Current();
	s_actionPhaseStarted = now;
	s_actionUseSent = false;
	StopNavMovement();
	if ( !phase )
	{
		// 0.12.0: kézi G/B szkriptelt sor sikeres végén a
		// küldetéslépés is lépjen tovább. Eddig csak az
		// automission léptetett, kézi módban a következő G
		// ugyanazt a lépést indította újra (körbejárás érzése).
		if ( !s_autoMission.Running() && !s_actionRunner.Failed() &&
			!s_actionStepId.empty() )
		{
			const AccessModMissionStep *cur =
				AccessModMission::CurrentStep();
			if ( cur && cur->id == s_actionStepId &&
				AccessModMission::HasNextStep() )
			{
				AccessModLog::Write(
					"Akciosor vege, lepes tovabb: %s",
					s_actionStepId.c_str() );
				s_actionStepId.clear();
				AccessModMission::NextStep( false );
				return;
			}
		}
		s_actionStepId.clear();
		return;
	}
	AccessModLog::Write( "Akciosegitseg fazis: %d/%d kind=%d cel=%s/%s",
		(int)s_actionRunner.Index() + 1, (int)s_actionRunner.Count(),
		phase->kind, phase->targetClass.c_str(),
		phase->targetName.c_str() );
	if ( phase->kind == AccessModAction::PHASE_NAV )
	{
		const AccessModMissionStep *step =
			AccessModMission::CurrentStep();
		s_navStepId = step ? step->id : "";
		// B követés: follow lépésnél (Alyx) és szkennerben
		// kiválasztott embernél a B is dinamikusan követ, nem csak
		// egyszer odavezet (0.9.4).
		s_navFollow = s_actionNavFollow ||
			( step && step->action == "follow" );
		s_navFollowClass = phase->targetClass;
		s_navFollowLastCheck = now;
		s_navFollowWaitingAnnounced = false;
		s_nav.SetGoalRadiusMeters( s_navFollow ? 2.0f : 1.4f );
		AccessModLog::Write( "Akciosegitseg odavezetes: kovetes=%d cel=%s",
			s_navFollow ? 1 : 0, phase->targetClass.c_str() );
		if ( phase->hasTargetPos )
		{
			// Rögzített célpont (0.9.9, vasútállomás): nem mozgó
			// entitást követünk, újratervezéskor sem vált célt.
			s_navFollow = false;
			AccessModLog::Write(
				"Akciosegitseg rogzitett cel: %.0f %.0f %.0f",
				phase->targetPos[0], phase->targetPos[1],
				phase->targetPos[2] );
			StartNavTo( AccessModNav::Vec3( phase->targetPos[0],
				phase->targetPos[1], phase->targetPos[2] ),
				step ? step->title : std::string( "a következő szakasz" ) );
			return;
		}
		RequestMissionNav( phase->targetClass, phase->targetName,
			s_navFollow ? "follow" :
				( step ? step->action : "goto" ),
			step ? step->id : "-" );
	}
}

static void UpdateActionAssist( float now )
{
	if ( !s_actionRunner.IsActive() || s_actionRunner.WaitingNav() )
		return;
	if ( AccessModSceneGuide::GuidancePaused() )
	{
		StopNavMovement();
		return;
	}
	const AccessModAction::Phase *phase = s_actionRunner.Current();
	if ( !phase )
		return;
	float elapsed = now - s_actionPhaseStarted;
	switch ( phase->kind )
	{
	case AccessModAction::PHASE_USE:
	case AccessModAction::PHASE_GRAB:
	case AccessModAction::PHASE_DROP:
		// 0.10.0: rövid E-impulzus. A megfogás/letevés kapcsoló:
		// ha a teljes fázis alatt nyomva tartanánk, a motor a
		// nyomva tartást ismételt használatnak veheti (láda
		// felvétele után azonnal leejtés, ajtó visszazárása).
		s_move.use = elapsed < 0.25f;
		break;
	case AccessModAction::PHASE_CLIMB:
		// Létrára lépés E-impulzussal, utána előre felfelé.
		s_move.use = elapsed < 0.25f;
		s_move.forward = true;
		break;
	case AccessModAction::PHASE_JUMP_FORWARD:
	case AccessModAction::PHASE_JUMP_DOWN:
		// Lassú nekifutás, hogy ne szaladjunk túl a ládán/párkányon.
		s_move.forward = true;
		s_move.walk = true;
		s_move.jump = elapsed < 0.25f;
		break;
	case AccessModAction::PHASE_CROUCH_JUMP:
		// Guggoló ugrás sorrendje: ugrás előre, majd a levegőben
		// guggolás (így fér át az ablakon). Egyszerre nyomva a
		// guggolás lenyomja az ugrást.
		s_move.forward = true;
		s_move.walk = true;
		s_move.jump = elapsed < 0.25f;
		s_move.duck = elapsed >= 0.2f;
		break;
	case AccessModAction::PHASE_PULL:
		// Gravitációs fegyver jobb gombja: tárgy magadhoz húzása.
		s_move.attack2 = true;
		break;
	case AccessModAction::PHASE_PUSH:
		// Gravitációs fegyver bal gombja: tárgy/ellenség ellökése,
		// energia-gömb kilövése. Rövid impulzus, nem tartós tűz.
		s_move.attack = elapsed < 0.25f;
		break;
	case AccessModAction::PHASE_CROUCH_FORWARD:
		s_move.forward = true;
		s_move.duck = true;
		s_move.walk = true;
		break;
	case AccessModAction::PHASE_BACK:
		s_move.back = true;
		break;
	case AccessModAction::PHASE_SPRINT_FORWARD:
		s_move.forward = true;
		s_move.speed = true;
		break;
	case AccessModAction::PHASE_FLASHLIGHT:
		if ( !s_actionUseSent )
		{
			s_actionUseSent = true;
			ExecClientCmd( "impulse 100" );
		}
		break;
	default:
		break;
	}
	std::string msg = s_actionRunner.Update( now );
	if ( !msg.empty() )
	{
		StopNavMovement();
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, false );
		StartActionPhase( now );
	}
}


// --- Automission (0.9.6) ---------------------------------------------------
// Kapcsolható mód, alapból kikapcsolva: a kézi mód az alapértelmezett.
// G egyszeri megnyomására lépésenként a B akciósorát futtatja,
// megérkezéskor automatikusan folytatja a következő küldetésponttal,
// jelenet alatt szünetel, harcban megáll és átadja az irányítást,
// G újraindításával vagy mozgásbillentyűvel leállítható.
static void StopAutomission( const std::string &reasonHu, bool announce )
{
	std::string msg = s_autoMission.Stop( reasonHu );
	s_autoMissionPendingStart = false;
	s_autoMissionStepActive = false;
	s_autoMissionStepId.clear();
	if ( announce && !msg.empty() )
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
	if ( !msg.empty() )
		AccessModLog::Write( "Automission leallitva: %s", reasonHu.c_str() );
}

static void StartAutomissionStep( float now )
{
	const AccessModMissionStep *step = AccessModMission::CurrentStep();
	s_autoMissionPendingStart = false;
	if ( !step )
	{
		StopAutomission( "nincs több küldetéslépés ezen a pályán.", true );
		return;
	}
	if ( step->combat || step->action == "combat" )
	{
		StopNavMovement();
		s_navFollow = false;
		s_actionRunner.Stop();
		s_nav.Stop( false );
		s_autoMission.Stop( "harc következik." );
		s_autoMissionStepActive = false;
		SpeakIfEnabled(
			"Automission: harc következik ennél a feladatnál: " +
			step->title + ". Megállok és átadom az irányítást. "
			"A T billentyű célpontot rögzít, a K a harcsegítség "
			"fokozatát váltja, az F12 tovább lép a feladattal, "
			"utána G újraindítja az automissiont.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Automission harc-atadas: lepes=%s",
			step->id.c_str() );
		return;
	}
	AccessModAction::Sequence seq = AccessModAction::Build( step->id,
		step->action, step->targetClass, step->targetName, step->title );
	s_actionNavFollow = step->action == "follow";
	s_autoMissionStepId = step->id;
	s_actionStepId.clear();
	s_autoMissionStepActive = true;
	std::string msg = s_actionRunner.Start( seq, now );
	SpeakIfEnabled( "Automission: " + step->title + ". " + msg,
		AccessModSpeechQueue::PRIO_RESPONSE, true );
	AccessModLog::Write( "Automission lepes indul: %s action=%s fazis=%d",
		step->id.c_str(), step->action.c_str(), (int)seq.phases.size() );
	StartActionPhase( now );
}

static void UpdateAutomission( float now )
{
	float dt = now - s_autoMissionLastUpdate;
	if ( dt < 0.0f || dt > 0.25f )
		dt = 0.016f;
	s_autoMissionLastUpdate = now;
	// O/I kézi lekérdezés watchdog: válasz nélkül is bemondás jár.
	if ( s_obstacleRequestTime > 0.0f &&
		now - s_obstacleRequestTime >= 3.0f )
	{
		s_obstacleRequestTime = -100.0f;
		SpeakIfEnabled( "Az akadály-lekérdezésre nem érkezett válasz "
			"a játéktól. Lehet, hogy még jelenet zajlik, vagy a "
			"karakter nincs játékban. Próbáld újra az O billentyűt.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Akadaly watchdog: nincs valasz 3 mp-en belul." );
	}
	if ( s_diagnoseRequestTime > 0.0f &&
		now - s_diagnoseRequestTime >= 3.0f )
	{
		s_diagnoseRequestTime = -100.0f;
		SpeakIfEnabled( "A diagnosztikára nem érkezett válasz a "
			"játéktól. Lehet, hogy még jelenet zajlik, vagy a "
			"karakter nincs játékban. Próbáld újra az I billentyűt.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Diagnosztika watchdog: nincs valasz 3 mp-en belul." );
	}
	if ( !s_autoMission.Running() )
		return;
	std::string sceneMsg;
	if ( s_autoMission.OnScenePauseChanged(
		AccessModSceneGuide::GuidancePaused(), sceneMsg ) &&
		!sceneMsg.empty() )
		SpeakIfEnabled( sceneMsg, AccessModSpeechQueue::PRIO_STATUS, false );
	if ( s_autoMissionStartDelay > 0.0f )
		s_autoMissionStartDelay -= dt;
	if ( AccessModSceneGuide::GuidancePaused() )
		return;
	if ( s_autoMissionPendingStart && s_autoMissionStartDelay <= 0.0f )
	{
		StartAutomissionStep( now );
		return;
	}
	if ( !s_autoMissionStepActive || s_actionRunner.IsActive() ||
		s_nav.IsActive() || s_pendingMissionNav )
		return;
	// Az aktuális lépés akciósora véget ért.
	s_autoMissionStepActive = false;
	const AccessModMissionStep *next = AccessModMission::NextStepPeek();
	bool success = !s_autoMission.Failed() && !s_actionRunner.Failed();
	using namespace AccessModAutoMission;
	Decision d = s_autoMission.StepFinished( success, next != NULL,
		next && ( next->combat || next->action == "combat" ) );
	AccessModLog::Write( "Automission lepes vege: %s siker=%d dontes=%d",
		s_autoMissionStepId.c_str(), success ? 1 : 0, (int)d );
	if ( d == DECIDE_ADVANCE || d == DECIDE_WAIT_SCENE )
	{
		AccessModMission::NextStep( false );
		const AccessModMissionStep *cur = AccessModMission::CurrentStep();
		SpeakIfEnabled( std::string( "Automission folytatja a "
			"következő küldetésponttal" ) +
			( cur ? ": " + cur->title + "." : "." ),
			AccessModSpeechQueue::PRIO_RESPONSE, false );
		s_autoMissionPendingStart = true;
		s_autoMissionStartDelay = 1.0f;
	}
	else if ( d == DECIDE_HANDOVER_COMBAT )
	{
		AccessModMission::NextStep( false );
		const AccessModMissionStep *cur = AccessModMission::CurrentStep();
		SpeakIfEnabled( std::string( "Automission: harc következik" ) +
			( cur ? ": " + cur->title : "" ) +
			". Megállok és átadom az irányítást. A T célpontot "
			"rögzít, a K a harcsegítség fokozatát váltja, az F12 "
			"tovább lép, utána G újraindítja az automissiont.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
	else if ( d == DECIDE_STOP_DONE )
	{
		SpeakIfEnabled( "Automission: ez volt az utolsó ismert "
			"küldetéspont ezen a pályán. Kézi mód: G odavezetés, "
			"B akciósegítség, Shift+F12 teszt-ugrás a következő "
			"pályára.", AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
	else if ( d == DECIDE_STOP_FAILED )
	{
		SpeakIfEnabled( "Automission megállt: ez a lépés nem "
			"sikerült automatikusan. Kézi mód: G odavezetés, "
			"B akciósegítség, I diagnosztika, F12 tovább lép a "
			"feladattal.", AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
}

// Képkockánkénti odavezetés: állapotgép döntése, nézés és mozgás
// végrehajtása, jelenet alatti szünet, kézi megszakítás mozgásbillentyűvel.
// Akadály-észlelés mozgás közben: közeledéskor automatikus bemondás
// kérése, elakadáskor (mozgásszándék mellett nincs haladás)
// ütközés-bemondás kérése. A trace szerveroldalon fut.
static void UpdateObstacleWatch( float now )
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer || AccessModSceneGuide::GuidancePaused() )
	{
		s_obstacleAnchorValid = false;
		return;
	}
	Vector o = pPlayer->GetAbsOrigin();
	AccessModNav::Vec3 pos( o.x, o.y, o.z );
	bool wantMove = s_move.forward ||
		( g_pInputSystem && g_pInputSystem->IsButtonDown( KEY_W ) );
	if ( !s_obstacleAnchorValid )
	{
		s_obstacleAnchorPos = pos;
		s_obstacleAnchorTime = now;
		s_obstacleAnchorValid = true;
		return;
	}
	float movedMeters = AccessModNav::Dist2D( pos, s_obstacleAnchorPos )
		/ 39.37f;
	float elapsed = now - s_obstacleAnchorTime;
	if ( elapsed >= 1.0f )
	{
		if ( wantMove && movedMeters < 0.12f &&
			now - s_obstacleLastCollision >= 5.0f )
		{
			s_obstacleLastCollision = now;
			ExecServerCmd( "accessmod_obstacle_request 2", true );
			AccessModLog::Write(
				"Utkozes eszlelve: mozgas-szamdek mellett %.2f m / %.1f mp",
				movedMeters, elapsed );
		}
		else if ( ( movedMeters >= 0.4f ||
				s_nav.IsActive() || s_actionRunner.IsActive() ) &&
			now - s_obstacleLastAuto >= 1.2f )
		{
			// Navigáció/akció alatt magától szól az akadályról,
			// külön O billentyű nélkül is (0.9.3); a szerver csak
			// közeli akadálynál válaszol, a kliens spamvéd.
			s_obstacleLastAuto = now;
			ExecServerCmd( "accessmod_obstacle_request 1" );
		}
		s_obstacleAnchorPos = pos;
		s_obstacleAnchorTime = now;
	}
}

// Szkennerben kiválasztott objektum friss pozícióval (Shift+V).
// NULL, ha nincs kiválasztás vagy már nem található.
static bool FindSelectedScanObject( AccessModScan::Object &out )
{
	if ( s_selectedScanId < 0 )
		return false;
	int rawCount = 0;
	std::vector<AccessModScan::Object> snapshot =
		CollectClientScan( rawCount );
	for ( size_t i = 0; i < snapshot.size(); ++i )
		if ( snapshot[i].id == s_selectedScanId )
		{
			out = snapshot[i];
			return true;
		}
	const AccessModScan::Object *cur = s_scanner.Current();
	if ( cur && cur->id == s_selectedScanId )
	{
		out = *cur;
		return true;
	}
	return false;
}

// Szerver útvonalválasz watchdog (0.9.4): ha a
// accessmod_nav_mission válasza 3 mp-en belül nem érkezik meg,
// kliensoldali szkennerből keressük a célt és odavezetünk; ha ott
// sincs, pontos okot mondunk, és az akciósor továbblép. Így a B
// és a G sosem akad el csendben.
static void UpdateMissionNavWatchdog( float now )
{
	if ( !s_pendingMissionNav )
		return;
	if ( now - s_pendingMissionNavSince < 3.0f )
		return;
	s_pendingMissionNav = false;
	AccessModLog::Write(
		"Odavezetes watchdog: szervervalasz nem erkezett 3 mp-en "
		"belul, kliensoldali celkereses: class=%s nev=%s action=%s",
		s_pendingMissionTargetClass.c_str(),
		s_pendingMissionTargetName.c_str(),
		s_pendingMissionAction.c_str() );
	int rawCount = 0;
	std::vector<AccessModScan::Object> snapshot =
		CollectClientScan( rawCount );
	const AccessModScan::Object *best = NULL;
	for ( size_t i = 0; i < snapshot.size(); ++i )
	{
		const AccessModScan::Object &o = snapshot[i];
		bool match = false;
		if ( s_pendingMissionTargetClass != "-" &&
			!s_pendingMissionTargetClass.empty() &&
			o.className == s_pendingMissionTargetClass )
			match = true;
		if ( s_pendingMissionTargetName != "-" &&
			!s_pendingMissionTargetName.empty() &&
			o.entityName == s_pendingMissionTargetName )
			match = true;
		if ( match && ( !best ||
			o.distanceMeters < best->distanceMeters ) )
			best = &o;
	}
	if ( best )
	{
		std::string name = AccessModScan::NameHu( *best );
		SpeakIfEnabled( "A szerver útvonala nem érkezett meg, "
			"kliensoldalon találtam célt: " + name + ", " +
			"odavezetlek hozzá.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		s_nav.SetGoalRadiusMeters( s_navFollow ? 2.0f : 1.4f );
		StartNavTo( AccessModNav::Vec3( best->pos[0], best->pos[1],
			best->pos[2] ), name );
		return;
	}
	if ( s_autoMission.Running() )
		s_autoMission.MarkFailed();
	SpeakIfEnabled(
		"Az odavezetés nem indul: a szerver útvonalválasza nem "
		"érkezett meg, és kliensoldalon sem találom a célt a "
		"közelben. Nyers entitás a kliensen: " +
		std::to_string( rawCount ) +
		". Az I billentyű diagnosztikát mond, az F12 tovább lép "
		"a feladattal, a Shift+F12 teszt-ugrás a következő pályára.",
		AccessModSpeechQueue::PRIO_RESPONSE, true );
	if ( s_actionRunner.IsActive() && s_actionRunner.WaitingNav() )
	{
		std::string msg = s_actionRunner.NavFailed( now );
		if ( !msg.empty() )
			SpeakIfEnabled( msg,
				AccessModSpeechQueue::PRIO_RESPONSE, false );
		StartActionPhase( now );
	}
}

static void UpdateNavigation()
{
	float nowEarly = gpGlobals ? gpGlobals->curtime : 0.0f;
	// Friss mozgásállapot minden képkockában: az akciósegítség és
	// a navigáció tölti ki, a CreateMove hook hajtja végre.
	s_move.Clear();
	UpdateMissionNavWatchdog( nowEarly );
	UpdateScanWatchdog( nowEarly );
	// Ajtóhasználat-bemondás (0.9.5): E megnyomására a szerver
	// megnézi, mi van előttünk; 0,7 mp múlva ellenőrzi, kinyílt-e
	// az ajtó. A nyitást maga a játék végzi az E-re.
	{
		bool useDown = g_pInputSystem &&
			g_pInputSystem->IsButtonDown( KEY_E );
		if ( useDown && !s_useKeyWasDown )
		{
			ExecServerCmd( "accessmod_use_check 0", true );
			s_useCheckAt = nowEarly + 0.7f;
		}
		s_useKeyWasDown = useDown;
		if ( s_useCheckAt > 0.0f && nowEarly >= s_useCheckAt )
		{
			s_useCheckAt = -100.0f;
			ExecServerCmd( "accessmod_use_check 1", true );
		}
	}
	UpdateActionAssist( nowEarly );
	UpdateAutomission( nowEarly );
	// Kovetes-mod: mozgo cel (Alyx) eseten idonkent ujrakeressuk a
	// celt es ujratervezunk, akkor is, ha mar megerkeztunk hozza.
	if ( s_navFollow && !AccessModSceneGuide::GuidancePaused() &&
		nowEarly - s_navFollowLastCheck >= 4.0f )
	{
		s_navFollowLastCheck = nowEarly;
		RequestScan( 5 );
	}
	if ( !s_nav.IsActive() )
	{
		UpdateObstacleWatch( nowEarly );
		return;
	}
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer || !engine )
	{
		s_move.Clear();
		return;
	}
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;

	// Kézi megszakítás: mozgásbillentyű lenyomása azonnal megállítja
	// az odavezetést, hogy a játékos mindig ura maradjon a mozgásnak.
	if ( g_pInputSystem && s_nav.GetState() == AccessModNav::STATE_MOVING &&
		( g_pInputSystem->IsButtonDown( KEY_W ) ||
		  g_pInputSystem->IsButtonDown( KEY_A ) ||
		  g_pInputSystem->IsButtonDown( KEY_S ) ||
		  g_pInputSystem->IsButtonDown( KEY_D ) ) )
	{
		StopNavMovement();
		s_navFollow = false;
		s_actionRunner.Stop();
		StopAutomission( "mozgásbillentyűvel átvetted az irányítást.", false );
		std::string msg = s_nav.Stop( false );
		SpeakIfEnabled( "Mozgásbillentyűt nyomtál, az odavezetés, az akciósegítség és az automission megállt.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Odavezetes kezi megszakitas mozgassal." );
		(void)msg;
		return;
	}

	s_nav.Configure( accessmod_nav_progress_interval.GetFloat() );
	Vector origin = pPlayer->GetAbsOrigin();
	QAngle view;
	engine->GetViewAngles( view );
	AccessModNav::Decision decision = s_nav.Update( now,
		AccessModNav::Vec3( origin.x, origin.y, origin.z ), view.y,
		AccessModSceneGuide::GuidancePaused() );

	if ( decision.hasDesiredYaw )
	{
		// Idoalapú simított fordulás (kb. 180 fok/mp), hogy a nézés
		// képkockasebességtől függetlenül egyenletesen forduljon.
		float dt = now - s_navLastFrameTime;
		if ( dt <= 0.0f || dt > 0.25f )
			dt = 0.016f;
		float yawErr = AccessModNav::AngleDiffDeg( decision.desiredYawDeg,
			view.y );
		float maxTurn = 180.0f * dt;
		float turn = yawErr;
		if ( turn > maxTurn ) turn = maxTurn;
		if ( turn < -maxTurn ) turn = -maxTurn;
		view.y += turn;
		engine->SetViewAngles( view );
		s_move.hasDesiredYaw = true;
		s_move.desiredYawDeg = view.y;
	}
	s_navLastFrameTime = now;
	s_move.forward = s_move.forward || decision.forward;
	s_move.back = s_move.back || decision.backward;
	s_move.strafeLeft = s_move.strafeLeft || decision.strafeLeft;
	s_move.strafeRight = s_move.strafeRight || decision.strafeRight;
	s_move.jump = s_move.jump || decision.jump;
	s_move.walk = s_move.walk || decision.walk;
	if ( now - s_navLastLog >= 2.0f )
	{
		s_navLastLog = now;
		AccessModLog::Write(
			"Odavezetes haladas: allapot=%d utpont=%d/%d jatekos=%.0f %.0f %.0f "
			"cel=%.0f %.0f %.0f elore=%d hatra=%d lassu=%d hatralevo_m=%.1f",
			decision.state, (int)s_nav.WaypointIndex() + 1,
			(int)s_nav.WaypointCount(), origin.x, origin.y, origin.z,
			s_nav.GoalPos().x, s_nav.GoalPos().y, s_nav.GoalPos().z,
			decision.forward ? 1 : 0, decision.backward ? 1 : 0,
			decision.walk ? 1 : 0,
			s_nav.RemainingMeters( AccessModNav::Vec3(
				origin.x, origin.y, origin.z ) ) );
	}
	if ( decision.use )
		s_move.use = true;
	if ( decision.requestStraightLine )
	{
		// Tervezési időtúllépés tartaléka: egyenes vonal a célhoz.
		std::vector<AccessModNav::Waypoint> path;
		path.push_back( AccessModNav::Waypoint( s_nav.GoalPos(),
			AccessModNav::WP_GOAL ) );
		AccessModLog::Write(
			"Odavezetes: tervezesi idotullepes, egyenes vonalu tartalek." );
		SpeakIfEnabled( s_nav.SetPath( path, now,
			AccessModNav::Vec3( origin.x, origin.y, origin.z ),
			s_navFollow ),
			AccessModSpeechQueue::PRIO_RESPONSE, false );
	}
	if ( decision.state == AccessModNav::STATE_ARRIVED &&
		s_actionRunner.IsActive() && s_actionRunner.WaitingNav() )
	{
		if ( s_autoMission.Running() )
			s_navFollow = false; // automission lép tovább, nem követ tovább
		std::string msg = s_actionRunner.NavArrived( now );
		if ( !msg.empty() )
			SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE,
				false );
		StartActionPhase( now );
	}
	else if ( decision.state == AccessModNav::STATE_ARRIVED && !s_navFollow )
	{
		// Megerkezeskor automatikus lepesvaltas, hogy a lanc
		// (allomas -> ter -> lakohaz -> tetok -> labor) G + varakozas
		// ritmusban vegigjarhato legyen a teleport jelenetig.
		const AccessModMissionStep *step =
			AccessModMission::CurrentStep();
		if ( step && step->id == s_navStepId &&
			step->action != "wait" && step->action != "combat" )
		{
			AccessModLog::Write(
				"Odavezetes megerkezes, automatikus lepesvaltas: %s",
				step->id.c_str() );
			s_navStepId.clear();
			AccessModMission::NextStep( false );
			// Következő küldetéspont felderítése és bemondása:
			// a lánc G újraindításával folytatható a teleportig.
			const AccessModMissionStep *next =
				AccessModMission::CurrentStep();
			if ( next && next != step )
				SpeakIfEnabled(
					"Következő küldetéspont: " + next->title +
					". A G billentyűvel derítem fel és vezetlek oda.",
					AccessModSpeechQueue::PRIO_RESPONSE, false );
		}
	}
	if ( !decision.messageHu.empty() )
	{
		bool critical = decision.state == AccessModNav::STATE_RECOVER_STOP ||
			decision.state == AccessModNav::STATE_FAILED;
		SpeakIfEnabled( decision.messageHu,
			critical ? AccessModSpeechQueue::PRIO_CRITICAL
				: AccessModSpeechQueue::PRIO_STATUS,
			critical );
		AccessModLog::Write( "Odavezetes: allapot=%d uzenet=%s",
			decision.state, decision.messageHu.c_str() );
	}
	if ( decision.state == AccessModNav::STATE_FAILED &&
		s_autoMission.Running() )
		s_autoMission.MarkFailed();
	if ( decision.state == AccessModNav::STATE_FAILED &&
		s_actionRunner.IsActive() && s_actionRunner.WaitingNav() )
	{
		std::string msg = s_actionRunner.NavFailed( now );
		if ( !msg.empty() )
			SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE,
				false );
		StartActionPhase( now );
	}
	if ( decision.requestReplan )
	{
		AccessModNav::Vec3 goal = s_nav.GoalPos();
		AccessModNav::Vec3 avoid;
		char cmd[256];
		if ( s_nav.CurrentWaypoint( avoid ) )
			snprintf( cmd, sizeof( cmd ),
				"accessmod_nav_path %.1f %.1f %.1f %.1f %.1f %.1f",
				goal.x, goal.y, goal.z, avoid.x, avoid.y, avoid.z );
		else
			snprintf( cmd, sizeof( cmd ),
				"accessmod_nav_path %.1f %.1f %.1f",
				goal.x, goal.y, goal.z );
		ExecServerCmd( cmd, true );
	}
	UpdateObstacleWatch( now );
}

static void RequestScanOverviewOrNext()
{
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter. Indíts új játékot vagy tölts be mentést.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	bool shift = g_pInputSystem &&
		( g_pInputSystem->IsButtonDown( KEY_LSHIFT ) ||
		  g_pInputSystem->IsButtonDown( KEY_RSHIFT ) );
	RequestScan( shift ? 2 : 1 );
}

static void CC_Scan() { RequestScanOverviewOrNext(); }
static ConCommand accessmod_scan( "accessmod_scan", CC_Scan,
	"Környezet áttekintése szkennerrel (Shift+parancs: következő objektum)" );

static void CC_ScanNext()
{
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter, ezért a "
			"szkenner nem tud objektumot választani. Indíts új "
			"játékot vagy tölts be mentést.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	SpeakIfEnabled( "Szkenner: következő objektum keresése.",
		AccessModSpeechQueue::PRIO_STATUS, false );
	RequestScan( 2 );
}
static ConCommand accessmod_scan_next( "accessmod_scan_next", CC_ScanNext,
	"Szkenner: következő objektum" );

static void CC_ScanPrev()
{
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter, ezért a "
			"szkenner nem tud objektumot választani. Indíts új "
			"játékot vagy tölts be mentést.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	SpeakIfEnabled( "Szkenner: előző objektum keresése.",
		AccessModSpeechQueue::PRIO_STATUS, false );
	RequestScan( 3 );
}
static ConCommand accessmod_scan_prev( "accessmod_scan_prev", CC_ScanPrev,
	"Szkenner: előző objektum" );

static void CC_ScanFilter()
{
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter, ezért a "
			"szkennerszűrő nem vált. Indíts új játékot vagy tölts "
			"be mentést.", AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	s_scanner.Configure( accessmod_scan_range.GetFloat(),
		accessmod_scan_clock.GetBool() );
	SpeakIfEnabled( s_scanner.CycleFilter(),
		AccessModSpeechQueue::PRIO_RESPONSE, true );
	RequestScan( 0 ); // friss pillanatkép a következő léptetéshez
}
static ConCommand accessmod_scan_filter( "accessmod_scan_filter",
	CC_ScanFilter, "Szkenner kategóriaszűrő váltása" );

static void CC_NavToggle()
{
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;
	// Automission fut: G újraindítása leállítja (0.9.6).
	if ( s_autoMission.Running() )
	{
		StopNavMovement();
		s_navFollow = false;
		s_actionRunner.Stop();
		s_nav.Stop( false );
		StopAutomission( "G billentyűvel leállítottad.", true );
		AccessModLog::Write( "Automission leallitva G billentyuvel." );
		return;
	}
	if ( s_nav.IsActive() || s_navFollow || s_actionRunner.IsActive() )
	{
		StopNavMovement();
		s_navFollow = false;
		s_actionRunner.Stop();
		std::string msg = s_nav.Stop( true );
		SpeakIfEnabled( msg.empty() ? "Odavezetés leállítva." : msg,
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Odavezetes leallitva G billentyuvel." );
		return;
	}
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Az odavezetés nem indul: még nincs játékban a "
			"karakter. Indíts új játékot vagy tölts be mentést, utána "
			"nyomd meg a G billentyűt.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	const AccessModMissionStep *step = AccessModMission::CurrentStep();
	s_navStepId = step ? step->id : "";
	bool scenePaused = AccessModSceneGuide::GuidancePaused();
	AccessModLog::Write(
		"Odavezetes G: lepes=%s action=%s target_class=%s jelenet_szunet=%d "
		"automission_convar=%d automission_fut=%d kivalasztott=%d",
		step ? step->id.c_str() : "-", step ? step->action.c_str() : "-",
		step ? step->targetClass.c_str() : "-", scenePaused ? 1 : 0,
		accessmod_automission.GetBool() ? 1 : 0,
		s_autoMission.Running() ? 1 : 0, s_selectedScanId );
	if ( scenePaused )
		SpeakIfEnabled( "Jelenet zajlik. Az odavezetést elindítom, de a "
			"mozgás a jelenet végéig szünetel, utána folytatódik.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	// Automission bekapcsolva és nincs szkenner-kiválasztás: G
	// egyszeri megnyomása végigvezet a küldetéspontokon (0.9.6).
	// Kiválasztott objektumnál a kézi G élvez elsőbbséget.
	if ( accessmod_automission.GetBool() )
	{
		if ( s_selectedScanId >= 0 )
		{
			// Régi szkenner-kiválasztás ne kerülje meg az automissiont.
			s_selectedScanId = -1;
			AccessModLog::Write( "Automission: regi szkenner-kivalasztas torolve" );
		}
		if ( !s_autoMission.Enabled() )
			s_autoMission.SetEnabled( true );
		using namespace AccessModAutoMission;
		Decision d = s_autoMission.Start( step != NULL,
			step && ( step->combat || step->action == "combat" ) );
		AccessModLog::Write( "Automission G inditas: lepes=%s dontes=%d",
			step ? step->id.c_str() : "-", (int)d );
		if ( d == DECIDE_START_STEP || d == DECIDE_WAIT_SCENE )
		{
			SpeakIfEnabled( "Automission indul: végigvezetlek a "
				"küldetéspontokon. Jelenet alatt szünetelek, "
				"harcban átadom az irányítást, G újraindításával "
				"leállíthatod.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			s_autoMissionPendingStart = true;
			s_autoMissionStartDelay = scenePaused ? 0.0f : 0.5f;
			return;
		}
		if ( d == DECIDE_HANDOVER_COMBAT )
		{
			SpeakIfEnabled( "Automission: harc következik ennél a "
				"feladatnál, ezért nem indulok el automatikusan. "
				"A T célpontot rögzít, a K a harcsegítség "
				"fokozatát váltja, az F12 tovább lép, utána G "
				"újraindítja az automissiont.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			return;
		}
		if ( d == DECIDE_STOP_NO_STEP )
		{
			SpeakIfEnabled( "Automission nem indul: ehhez a pályához "
				"még nincs küldetésútmutató. Kézi mód: V szkenner, "
				"Shift+V kiválasztás, G odavezetés, B akciósegítség.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			return;
		}
	}
	// Szkennerben kiválasztott objektum (Shift+V) elsőbbséget élvez:
	// G odavezet hozzá, embernél követéssel. V áttekintés törli a
	// kiválasztást, utána G újra a küldetéscélhoz vezet.
	{
		AccessModScan::Object selected;
		if ( FindSelectedScanObject( selected ) )
		{
			std::string name = AccessModScan::NameHu( selected );
			s_navFollow = AccessModScan::IsPersonClass(
				selected.className ) ||
				AccessModScan::Categorize( selected ) ==
					AccessModScan::CAT_ALLY;
			s_navFollowClass = selected.className;
			s_navFollowLastCheck = now;
			s_navFollowWaitingAnnounced = false;
			s_followLastAnnounce = now;
			s_nav.SetGoalRadiusMeters( s_navFollow ? 2.0f : 1.4f );
			SpeakIfEnabled(
				"Odavezetés a kiválasztott célhoz: " + name + ", " +
				std::to_string( (int)( selected.distanceMeters + 0.5f ) ) +
				" méter, " +
				AccessModScan::DirectionHu( selected.bearingDeg ) +
				( s_navFollow
					? ". Követem, ha továbbindul, és bemondom, hol van."
					: "." ),
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			AccessModLog::Write(
				"Odavezetes kivalasztott celhoz: id=%d class=%s kovetes=%d",
				selected.id, selected.className.c_str(),
				s_navFollow ? 1 : 0 );
			StartNavTo( AccessModNav::Vec3( selected.pos[0],
				selected.pos[1], selected.pos[2] ), name );
			return;
		}
		if ( s_selectedScanId >= 0 )
		{
			SpeakIfEnabled(
				"A szkennerben kiválasztott objektum már nem "
				"található, ezért a küldetéscélhoz vezetlek. "
				"Shift+V-vel újra választhatsz objektumot.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			s_selectedScanId = -1;
		}
	}
	if ( step && ( step->action == "wait" || step->action == "combat" ) )
	{
		// Várakozás/harc lépésnél nincs odavezetési cél. Eddig a
		// G ilyenkor a pálya kijáratát oldotta fel célként
		// (napló: G-Man jelenet alatt 66 méteres kijárathoz
		// vezetett volna zárt területeken át).
		SpeakIfEnabled( step->action == "wait"
			? "Ez jelenet vagy várakozás: nincs odavezetési cél. "
				"Hallgasd végig, utána az F12 vagy a következő "
				"feladat bemondása után nyomd meg újra a G billentyűt."
			: "Harc következik ennél a feladatnál. A T billentyű "
				"célpontot rögzít, a K a harcsegítség fokozatát "
				"váltja, az F12 tovább lép a feladattal.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Odavezetes G wait/combat lepesnel nem indul: %s",
			step->id.c_str() );
		return;
	}
	if ( step )
	{
		// 0.10.1: szkriptelt lépésnél a G is a szkriptelt sort
		// indítja, nem a nyers célt (kihallgatásnál nem egyenesen
		// Barneyra zárt ajtón át, ablaknál nem a létrára vissza).
		AccessModAction::Sequence seq = AccessModAction::Build(
			step->id, step->action, step->targetClass,
			step->targetName, step->title );
		if ( seq.scripted && !seq.phases.empty() )
		{
			// 0.12.0: rögzített célpontos szkriptelt lépésnél
			// (vasútállomás első lépései) is a sor fusson:
			// bemondja a támpontot és a végén lép a feladat.
			s_actionStepId = step->id;
			s_actionNavFollow = step->action == "follow";
			std::string msg = s_actionRunner.Start( seq, now );
			SpeakIfEnabled( msg,
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			StartActionPhase( now );
			return;
		}
	}
	if ( step && step->hasTargetPos )
	{
		std::string name = step->title.empty()
			? std::string( "a következő feladat célja" ) : step->title;
		s_navFollow = step->action == "follow";
		s_navFollowClass = step->targetClass;
		s_navFollowLastCheck = now;
		s_navFollowWaitingAnnounced = false;
		s_nav.SetGoalRadiusMeters( s_navFollow ? 2.0f : 1.4f );
		StartNavTo( AccessModNav::Vec3( step->targetPos[0],
			step->targetPos[1], step->targetPos[2] ), name );
		return;
	}
	if ( step && ( !step->targetClass.empty() || !step->targetName.empty() ) )
	{
		s_navFollow = step->action == "follow";
		s_navFollowClass = step->targetClass;
		s_navFollowLastCheck = now;
		s_navFollowWaitingAnnounced = false;
		SpeakIfEnabled( s_navFollow
			? "Követés indul: megkeresem a teljes pályán, akit "
				"követned kell, és odavezetlek hozzá. Ha továbbindul, "
				"követem."
			: "Odavezetés indul: megkeresem a küldetéscélt a teljes "
				"pályán, és útvonalat tervezek hozzá.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		RequestMissionNav( step->targetClass, step->targetName,
			step->action, step->id );
		return;
	}
	if ( step )
	{
		// Koordinata es celentitas nelkuli lepes (goto/puzzle/use):
		// szerveroldali feloldas a palya kijaratara/landmarkjara, hogy
		// G minden lepesnel valos celt kapjon es soha ne legyen csendes.
		s_navFollow = false;
		SpeakIfEnabled( "Odavezetés indul a következő szakasz felé: " +
			step->title + ". Cél keresése a teljes pályán, útvonal "
			"tervezése.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		RequestMissionNav( "-", "-", step->action, step->id );
		return;
	}
	const AccessModScan::Object *selected = s_scanner.Current();
	if ( selected )
	{
		s_navFollow = false;
		StartNavTo( AccessModNav::Vec3( selected->pos[0],
			selected->pos[1], selected->pos[2] ),
			AccessModScan::NameHu( *selected ) );
		return;
	}
	SpeakIfEnabled(
		"Ehhez a pályához még nincs küldetésútmutató, ezért nincs "
		"rögzített cél. A V billentyűvel nézd át a környezetet, "
		"Shift+V-vel válassz objektumot, majd a G billentyűvel "
		"odavezetlek hozzá.",
		AccessModSpeechQueue::PRIO_RESPONSE, true );
}
static ConCommand accessmod_nav_toggle( "accessmod_nav_toggle",
	CC_NavToggle,
	"Automatikus odavezetés indítása / leállítása az aktuális célhoz" );

static void CC_NavStop()
{
	StopAutomission( "odavezetés-leállító paranccsal.", true );
	StopNavMovement();
	s_navFollow = false;
	std::string msg = s_nav.Stop( true );
	if ( !msg.empty() )
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
}
static ConCommand accessmod_nav_stop( "accessmod_nav_stop", CC_NavStop,
	"Automatikus odavezetés leállítása" );

static void CC_ContextAction()
{
	float now = gpGlobals ? gpGlobals->curtime : 0.0f;
	bool shift = g_pInputSystem &&
		( g_pInputSystem->IsButtonDown( KEY_LSHIFT ) ||
		  g_pInputSystem->IsButtonDown( KEY_RSHIFT ) );
	AccessModLog::Write( "B billentyu: shift=%d akcio_aktiv=%d "
		"kivalasztott_id=%d jelenet_szunet=%d",
		shift ? 1 : 0, s_actionRunner.IsActive() ? 1 : 0,
		s_selectedScanId,
		AccessModSceneGuide::GuidancePaused() ? 1 : 0 );
	if ( s_autoMission.Running() && !shift )
		StopAutomission( "B billentyűvel kézi akciósegítséget "
			"kértél.", true );
	if ( shift )
	{
		// Shift+B: diagnosztika a közeli entitásokról és a célról.
		const AccessModMissionStep *step =
			AccessModMission::CurrentStep();
		char cmd[512];
		snprintf( cmd, sizeof( cmd ),
			"accessmod_diagnose_request %s %s %s %s",
			step && !step->targetClass.empty()
				? step->targetClass.c_str() : "-",
			step && !step->targetName.empty()
				? step->targetName.c_str() : "-",
			step && !step->action.empty() ? step->action.c_str() : "goto",
			step ? step->id.c_str() : "-" );
		SpeakIfEnabled( "Diagnosztika kérése: közeli entitások és a "
			"küldetéscél feloldása.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		ExecServerCmd( cmd, true );
		return;
	}
	if ( s_actionRunner.IsActive() )
	{
		StopNavMovement();
		s_nav.Stop( false );
		// Követés közben B újranyomása nem állítja le a követést,
		// csak a következő rész-lépésre ugrik.
		std::string msg = s_actionRunner.Skip( now );
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
		StartActionPhase( now );
		return;
	}
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Az akciósegítség nem indul: még nincs játékban "
			"a karakter. Indíts új játékot vagy tölts be mentést, "
			"utána nyomd meg újra a B billentyűt.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Akciosegitseg nem indul: nincs karakter." );
		return;
	}
	const AccessModMissionStep *step = AccessModMission::CurrentStep();
	AccessModAction::Sequence seq;
	s_actionNavFollow = false;
	// Szkennerben kiválasztott objektum (Shift+V) elsőbbséget élvez:
	// B odavezet hozzá és végrehajtja a hozzá tartozó akciót
	// (embernél követés/megállás előtte, tárgynál felvétel/használat).
	AccessModScan::Object selected;
	bool haveSelected = FindSelectedScanObject( selected );
	if ( haveSelected )
	{
		seq = AccessModAction::SelectedSequence( selected );
		s_actionStepId.clear();
		s_actionNavFollow = AccessModScan::IsPersonClass(
			selected.className ) ||
			AccessModScan::Categorize( selected ) ==
				AccessModScan::CAT_ALLY;
		SpeakIfEnabled( "Akció a kiválasztott célra: " +
			AccessModScan::NameHu( selected ) + ".",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
	else
	{
		if ( s_selectedScanId >= 0 )
		{
			SpeakIfEnabled(
				"A szkennerben kiválasztott objektum már nem "
				"található, ezért az aktuális feladat akcióját "
				"indítom. Shift+V-vel újra választhatsz.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
			s_selectedScanId = -1;
		}
		if ( step )
		{
			seq = AccessModAction::Build( step->id, step->action,
				step->targetClass, step->targetName, step->title );
			s_actionStepId = step->id;
			s_actionNavFollow = step->action == "follow";
		}
		else
		{
			// Nincs küldetéslépés és nincs kiválasztás: általános
			// akció a legközelebbi használható/felvehető célra,
			// hogy a B ilyenkor is induljon bemondással.
			int rawCount = s_lastScanRawCount;
			std::vector<AccessModScan::Object> snapshot =
				s_scanner.Ordered();
			const AccessModScan::Object *best = NULL;
			for ( size_t i = 0; i < snapshot.size(); ++i )
			{
				int cat = AccessModScan::Categorize( snapshot[i] );
				if ( cat == AccessModScan::CAT_PICKUP ||
					cat == AccessModScan::CAT_USABLE ||
					cat == AccessModScan::CAT_DOOR ||
					AccessModScan::IsPersonClass(
						snapshot[i].className ) )
				{
					if ( !best || snapshot[i].distanceMeters <
						best->distanceMeters )
						best = &snapshot[i];
				}
			}
			if ( best )
			{
				seq = AccessModAction::SelectedSequence( *best );
				s_actionNavFollow = AccessModScan::IsPersonClass(
					best->className );
				SpeakIfEnabled(
					"Nincs rögzített feladat ezen a pályán, a "
					"legközelebbi célra indítom az akciót: " +
					AccessModScan::NameHu( *best ) + ".",
					AccessModSpeechQueue::PRIO_RESPONSE, true );
			}
			else
			{
				SpeakIfEnabled(
					"Az akciósegítség nem indul: ezen a pályán nincs "
					"rögzített feladat, és a közelben nem találok "
					"használható vagy felvehető célt. Nyers entitás "
					"a kliensen: " + std::to_string( rawCount ) +
					". A V billentyű áttekintést mond, Shift+V-vel "
					"választhatsz objektumot, utána B indítja az "
					"akciót rajta.",
					AccessModSpeechQueue::PRIO_RESPONSE, true );
				AccessModLog::Write(
					"Akciosegitseg nem indul: nincs lepes es nincs cel, "
					"nyers_entitas=%d", rawCount );
				return;
			}
		}
	}
	if ( seq.phases.empty() )
	{
		SpeakIfEnabled(
			"Az akciósegítség nem indul: ehhez a feladathoz nincs "
			"akciósor. Az F7 bemondja a feladatot, a G odavezetést "
			"indít, Shift+V-vel objektumot választhatsz.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Akciosegitseg nem indul: ures akciosor." );
		return;
	}
	if ( AccessModSceneGuide::GuidancePaused() )
		SpeakIfEnabled(
			"Jelenet zajlik: az akciósegítség elindul, de a mozgás "
			"a jelenet végéig szünetel, utána folytatódik.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	std::string msg = s_actionRunner.Start( seq, now );
	SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
	AccessModLog::Write( "Akciosegitseg indul: lepes=%s fazis=%d "
		"szkriptelt=%d kovetes=%d kivalasztott=%d",
		step ? step->id.c_str() : "-", (int)seq.phases.size(),
		seq.scripted ? 1 : 0, s_actionNavFollow ? 1 : 0,
		haveSelected ? 1 : 0 );
	StartActionPhase( now );
}
static ConCommand accessmod_context_action( "accessmod_context_action",
	CC_ContextAction,
	"Kontextus-akcio: resz-lepesek soraban segit (Shift+parancs: diagnosztika)" );

static void CC_Diagnose()
{
	const AccessModMissionStep *step = AccessModMission::CurrentStep();
	char cmd[512];
	snprintf( cmd, sizeof( cmd ), "accessmod_diagnose_request %s %s %s %s",
		step && !step->targetClass.empty() ? step->targetClass.c_str() : "-",
		step && !step->targetName.empty() ? step->targetName.c_str() : "-",
		step && !step->action.empty() ? step->action.c_str() : "goto",
		step ? step->id.c_str() : "-" );
	// 0.9.5: kliensoldali entitásgyűjtés nincs (összeomlás-
	// javítás); a diagnosztika a szerver célfeloldását kéri.
	{
		char buf[640];
		snprintf( buf, sizeof( buf ),
			"Diagnosztika: automission %s, fut: %s. Jelenetszünet: %s. "
			"Utolsó szkenner: %d objektum, %d darabban érkezett, "
			"nyers entitás %d. Feladat: %s. Kérem a szerver "
			"célfeloldását is.",
			accessmod_automission.GetBool() ? "bekapcsolva" : "kikapcsolva",
			s_autoMission.Running() ? "igen" : "nem",
			AccessModSceneGuide::GuidancePaused() ? "igen" : "nem",
			s_lastScanObjectCount, s_lastScanChunks, s_lastScanRawCount,
			step ? step->title.c_str() : "nincs" );
		SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModLog::Write( "Diagnosztika helyi: %s", buf );
	}
	s_diagnoseRequestTime = gpGlobals ? gpGlobals->curtime : 0.0f;
	AccessModLog::Write( "Diagnosztika keres a szervernek." );
	ExecServerCmd( cmd, true );
}
static ConCommand accessmod_diagnose( "accessmod_diagnose", CC_Diagnose,
	"Diagnosztika bemondasa: kozeli entitasok, kuldetescel-feloldas" );

static void CC_Obstacle()
{
	if ( !C_BasePlayer::GetLocalPlayer() )
	{
		SpeakIfEnabled( "Még nincs játékban a karakter, ezért nem tudom "
			"megmondani, mi van előtted.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	s_obstacleRequestTime = gpGlobals ? gpGlobals->curtime : 0.0f;
	SpeakIfEnabled( "Akadály vizsgálata folyamatban: mi van előtted.",
		AccessModSpeechQueue::PRIO_STATUS, false );
	ExecServerCmd( "accessmod_obstacle_request 0", true );
}
static ConCommand accessmod_obstacle( "accessmod_obstacle", CC_Obstacle,
	"Mi van elottem: akadaly bemondasa tavolsaggal es szabad irannyal" );

// --- Akadálymentes billentyűbeállítás --------------------------------------
// Művelet kiválasztása után a következő billentyűleütést rögzítjük az
// IInputSystem képkockánkénti lekérdezésével (GetButtonPressedTick).
// Ütközésnél és NVDA-figyelmeztetésnél a bemondott menü döntési szintje
// nyílik meg. A kész kiosztást bind/unbind konzolparancsokkal
// érvényesítjük, és cfg-profilba mentjük.

static std::string KeyProfilePath( const std::string &fileName )
{
	std::string path = s_gameDir;
	if ( !path.empty() && path[path.size() - 1] != '\\' && path[path.size() - 1] != '/' )
		path += "\\";
	path += "cfg\\";
	path += fileName;
	return path;
}

static bool ReadTextFile( const std::string &path, std::string &out )
{
	FILE *f = fopen( path.c_str(), "rb" );
	if ( !f )
		return false;
	char buf[4096];
	size_t n;
	out.clear();
	while ( ( n = fread( buf, 1, sizeof( buf ), f ) ) > 0 )
		out.append( buf, n );
	fclose( f );
	return true;
}

static bool WriteTextFile( const std::string &path, const std::string &text )
{
	FILE *f = fopen( path.c_str(), "wb" );
	if ( !f )
		return false;
	fwrite( text.data(), 1, text.size(), f );
	fclose( f );
	return true;
}

// A kiosztás érvényesítése a motorban: előbb levesszük azokat a
// billentyűket, amelyek már nem szerepelnek benne, majd bindolunk.
static void ApplyKeyLayout()
{
	std::vector<std::string> current;
	int n = 0;
	const AccessModKeys::ActionDef *defs = AccessModKeys::Actions( n );
	for ( int i = 0; i < n; ++i )
	{
		std::string key = s_keys.KeyFor( i );
		if ( !key.empty() )
			current.push_back( key );
	}
	char cmd[256];
	for ( size_t i = 0; i < s_appliedKeys.size(); ++i )
	{
		bool stillUsed = false;
		for ( size_t j = 0; j < current.size(); ++j )
			if ( current[j] == s_appliedKeys[i] )
				stillUsed = true;
		if ( !stillUsed )
		{
			snprintf( cmd, sizeof( cmd ), "unbind \"%s\"", s_appliedKeys[i].c_str() );
			ExecClientCmd( cmd, true );
		}
	}
	for ( int i = 0; i < n; ++i )
	{
		std::string key = s_keys.KeyFor( i );
		if ( key.empty() )
			continue;
		snprintf( cmd, sizeof( cmd ), "bind \"%s\" \"%s\"",
			key.c_str(), defs[i].command );
		ExecClientCmd( cmd, true );
	}
	s_appliedKeys = current;
}

static bool SaveKeyProfile( const std::string &fileName = "accessmod_keys.cfg" )
{
	std::string path = KeyProfilePath( fileName );
	bool ok = WriteTextFile( path, s_keys.SerializeCfg() );
	AccessModLog::Write( "Billentyukiosztas mentese: %s (%s)",
		path.c_str(), ok ? "sikerult" : "SIKERTELEN" );
	return ok;
}

// Ha még nincs felhasználói profil, a motor aktuális kötéseiből olvassuk
// ki a játékbillentyűket, hogy a menü a valóságot mutassa (a felhasználó
// a játék saját beállításaiban is átállíthatta őket).
static void SyncKeysFromEngine()
{
	if ( !gameuifuncs || !g_pInputSystem )
		return;
	int n = 0;
	const AccessModKeys::ActionDef *defs = AccessModKeys::Actions( n );
	for ( int i = 0; i < n; ++i )
	{
		ButtonCode_t code = gameuifuncs->GetButtonCodeForBind( defs[i].command );
		if ( code == BUTTON_CODE_INVALID || code == KEY_NONE )
			continue;
		const char *name = g_pInputSystem->ButtonCodeToString( code );
		if ( name && name[0] )
			s_keys.SetKeyRaw( i, name );
	}
	AccessModLog::Write( "Billentyukiosztas a motor aktualis koteseibol olvasva." );
}

static void LoadKeyProfile()
{
	std::string text;
	if ( ReadTextFile( KeyProfilePath( "accessmod_keys.cfg" ), text ) )
	{
		int ignored = 0;
		int applied = s_keys.ParseCfg( text, &ignored );
		AccessModLog::Write( "Felhasznaloi billentyuprofil betoltve: %d hozzarendeles, %d ismeretlen sor kihagyva.",
			applied, ignored );
	}
	else
	{
		SyncKeysFromEngine();
	}
	s_menu.SetKeyLayout( &s_keys );
	ApplyKeyLayout();
}

// Rögzítés indítása: a következő billentyűleütés lesz az új billentyű.
static void BeginKeyCapture( int action )
{
	std::string msg = s_rebind.Begin( &s_keys, action );
	SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
	if ( s_rebind.GetState() == AccessModKeys::RebindSession::STATE_WAITING_KEY )
	{
		s_capturingKey = true;
		s_captureStartTick = g_pInputSystem ? g_pInputSystem->GetPollTick() : 0;
	}
}

// A rögzítés/ döntés lezárása: érvényesítés, mentés, visszajelzés,
// visszatérés a billentyűlistára.
static void FinishKeyCapture( const std::string &msg )
{
	s_capturingKey = false;
	if ( s_rebind.GetState() == AccessModKeys::RebindSession::STATE_DONE )
	{
		ApplyKeyLayout();
		SaveKeyProfile();
	}
	SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
	s_menu.ReturnToKeys( s_rebind.Action() );
	AccessModSpeech::Speak( s_menu.AnnounceText(),
		AccessModSpeechQueue::PRIO_STATUS, false );
}

// Egy rögzített billentyű feldolgozása; ütközés/figyelmeztetés esetén a
// menü döntési szintje nyílik meg.
static void HandleCapturedKey( const std::string &keyName )
{
	std::string msg = s_rebind.FeedKey( keyName );
	using namespace AccessModKeys;
	if ( s_rebind.GetState() == RebindSession::STATE_CONFLICT )
	{
		s_capturingKey = false;
		s_menu.OpenKeysConflict();
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModSpeech::Speak( s_menu.AnnounceText(),
			AccessModSpeechQueue::PRIO_STATUS, false );
	}
	else if ( s_rebind.GetState() == RebindSession::STATE_NVDA_WARN )
	{
		s_capturingKey = false;
		s_menu.OpenKeysNvdaWarn();
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
		AccessModSpeech::Speak( s_menu.AnnounceText(),
			AccessModSpeechQueue::PRIO_STATUS, false );
	}
	else
	{
		FinishKeyCapture( msg );
	}
}

// Képkockánkénti rögzítés: az első, a rögzítés kezdete után lenyomott
// billentyűt/egérgombot vesszük új billentyűnek. Az Escape megszakít.
static void UpdateKeyCapture()
{
	if ( !s_capturingKey || !g_pInputSystem )
		return;
	for ( int code = KEY_FIRST + 1; code <= MOUSE_LAST; ++code )
	{
		if ( g_pInputSystem->GetButtonPressedTick( (ButtonCode_t)code ) > s_captureStartTick )
		{
			const char *name = g_pInputSystem->ButtonCodeToString( (ButtonCode_t)code );
			if ( name && name[0] )
				HandleCapturedKey( name );
			return;
		}
	}
}

static std::string SanitizeProfileName( const char *pArg )
{
	std::string name = pArg ? pArg : "";
	std::string clean;
	for ( size_t i = 0; i < name.size(); ++i )
	{
		char c = name[i];
		if ( isalnum( (unsigned char)c ) || c == '_' || c == '-' || c == '.' )
			clean += c;
	}
	if ( clean.empty() )
		clean = "accessmod_keys_export";
	if ( clean.size() < 4 || clean.compare( clean.size() - 4, 4, ".cfg" ) != 0 )
		clean += ".cfg";
	return clean;
}

// --- Bemondott saját menü (egyesített kiadás: játékválasztás egy menüből) ---
// Főmenü: Folytatás / Játékválasztás (Half-Life 2, Episode One, Episode Two)
// / Beállítások / Kilépés; kampányonként új játék és fejezetválasztás.
// Az állapotgép motorfüggetlen (shared/spoken_menu.h), itt csak a
// bemondás és a végrehajtás (map/load/quit/convar) történik.
static void AnnounceMenu( bool interrupt = true )
{
	s_menu.SetAutoMission( accessmod_automission.GetBool() );
	AccessModSpeech::Speak( s_menu.AnnounceText(), AccessModSpeechQueue::PRIO_RESPONSE, interrupt );
}

// Pályabetöltés figyelése képkockánként. Hiba vagy időtúllépés
// esetén bemondjuk, mi történt, naplózunk, és újranyitjuk a
// bemondott menüt, hogy a felhasználó újra próbálhassa vagy másik
// kampányt választhasson.
static void UpdateMapLoadWatch( float frametime )
{
	if ( !s_mapWatch.IsPending() || !engine )
		return;
	std::string map = s_mapWatch.Map();
	std::string label = s_mapWatch.Label();
	AccessModMapWatch::Result result =
		s_mapWatch.Update( frametime, engine->MapLoadFailed() );
	if ( result == AccessModMapWatch::RESULT_NONE )
		return;
	std::string text;
	if ( result == AccessModMapWatch::RESULT_FAILED )
	{
		AccessModLog::Write( "Palyabetoltes SIKERTELEN (MapLoadFailed): %s (%s)",
			map.c_str(), label.c_str() );
		text = "Hiba: a pálya nem töltődött be: " + label +
			(map.empty() ? std::string( "." ) : " (" + map + ").") +
			" Lehet, hogy a pálya fájlja hiányzik a telepítésből, vagy"
			" a Half-Life 2 másik Steam könyvtárban van, mint a Source"
			" SDK Base. Visszatértem a menübe.";
	}
	else
	{
		AccessModLog::Write( "Palyabetoltes IDOTULLEPES: %s (%s)",
			map.c_str(), label.c_str() );
		text = "Hiba: a pálya nem töltődött be időben: " + label +
			(map.empty() ? std::string( "." ) : " (" + map + ").") +
			" Visszatértem a menübe; próbáld újra, vagy válassz másik"
			" kampányt.";
	}
	SpeakIfEnabled( text, AccessModSpeechQueue::PRIO_RESPONSE, true );
	s_menu.Open();
	AnnounceMenu( false );
}

static void ExecuteMenuAction( const AccessModMenu::Action &a )
{
	using namespace AccessModMenu;
	char cmd[256];
	switch ( a.type )
	{
	case ACTION_CONTINUE:
		SpeakIfEnabled( "Folytatás: a legutóbbi gyorsmentés betöltése.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		s_mapWatch.Start( "", "Folytatás" );
		ExecClientCmd( "load quick", true );
		break;
	case ACTION_NEW_GAME:
	case ACTION_CHAPTER:
	{
		snprintf( cmd, sizeof( cmd ), "map %s", a.map.c_str() );
		AccessModLog::Write( "Menu: palya inditasa: %s (kampany: %s)",
			a.map.c_str(), AccessModCampaign::Folder( a.campaign ) );
		std::string text = a.type == ACTION_NEW_GAME
			? std::string( "Új játék indítása: " ) +
				AccessModCampaign::NameHu( a.campaign ) + ". Betöltés folyamatban."
			: std::string( "Fejezet indítása: " ) +
				AccessModCampaign::NameHu( a.campaign ) + ". Betöltés folyamatban.";
		SpeakIfEnabled( text, AccessModSpeechQueue::PRIO_RESPONSE, true );
		s_mapWatch.Start( a.map, AccessModCampaign::NameHu( a.campaign ) );
		ExecClientCmd( cmd, true );
		break;
	}
	case ACTION_TEST_NEXT_MAP:
		TestJumpNextMap();
		break;
	case ACTION_QUIT:
		SpeakIfEnabled( "Kilépés a játékból.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		ExecClientCmd( "quit", true );
		break;
	case ACTION_SETTING:
		if ( a.setting == "speech" )
		{
			bool on = !accessmod_speech_enabled.GetBool();
			accessmod_speech_enabled.SetValue( on ? 1 : 0 );
			AccessModSpeech::Speak( on ? "Beszéd bekapcsolva." : "Beszéd kikapcsolva.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
		}
		else if ( a.setting == "health_warnings" )
		{
			bool on = !accessmod_health_warnings.GetBool();
			accessmod_health_warnings.SetValue( on ? 1 : 0 );
			SpeakIfEnabled( on ? "Alacsony életerő figyelmeztetése bekapcsolva."
				: "Alacsony életerő figyelmeztetése kikapcsolva.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
		}
		else if ( a.setting == "combat_assist" )
		{
			int level = ( accessmod_combat_assist.GetInt() + 1 ) % 4;
			accessmod_combat_assist.SetValue( level );
			if ( level < 2 )
				StopAutoFire();
			AnnounceCombatMode();
		}
		else if ( a.setting == "automission" )
		{
			bool on = !accessmod_automission.GetBool();
			accessmod_automission.SetValue( on ? 1 : 0 );
			if ( !on )
			{
				StopNavMovement();
				s_navFollow = false;
				s_actionRunner.Stop();
				s_nav.Stop( false );
			}
			std::string msg = s_autoMission.SetEnabled( on );
			s_autoMissionPendingStart = false;
			s_autoMissionStepActive = false;
			s_menu.SetAutoMission( on );
			SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
			AccessModLog::Write( "Automission menukapcsolo: %d", on ? 1 : 0 );
			AnnounceMenu( false );
		}
		else if ( a.setting == "version" )
		{
			CheckForUpdate( true );
		}
		else if ( a.setting == "auto_fire" )
		{
			bool on = !accessmod_combat_auto_fire.GetBool();
			accessmod_combat_auto_fire.SetValue( on ? 1 : 0 );
			SpeakIfEnabled( on ? "Automatikus tüzelés bekapcsolva."
				: "Automatikus tüzelés kikapcsolva.",
				AccessModSpeechQueue::PRIO_RESPONSE, true );
		}
		break;
	case ACTION_KEY_REBIND:
		BeginKeyCapture( AccessModKeys::FindAction( a.setting ) );
		break;
	case ACTION_KEYS_RESET:
		s_keys.ResetDefaults();
		ApplyKeyLayout();
		SaveKeyProfile();
		SpeakIfEnabled( "Alapértelmezett billentyűkiosztás visszaállítva és elmentve.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
		AnnounceMenu();
		break;
	case ACTION_KEYS_CONFLICT_CHOICE:
	{
		using namespace AccessModKeys;
		RebindSession::ConflictChoice choice =
			a.setting == "swap" ? RebindSession::CHOICE_SWAP
			: ( a.setting == "overwrite" ? RebindSession::CHOICE_OVERWRITE
				: RebindSession::CHOICE_CANCEL );
		FinishKeyCapture( s_rebind.ResolveConflict( choice ) );
		break;
	}
	case ACTION_KEYS_NVDA_CHOICE:
	{
		bool proceed = ( a.setting == "confirm" );
		std::string msg = s_rebind.ConfirmNvda( proceed );
		if ( s_rebind.GetState() == AccessModKeys::RebindSession::STATE_CONFLICT )
		{
			// NVDA-figyelmeztetés után még ütközés is lehet.
			s_menu.OpenKeysConflict();
			SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
			AccessModSpeech::Speak( s_menu.AnnounceText(),
				AccessModSpeechQueue::PRIO_STATUS, false );
		}
		else
		{
			FinishKeyCapture( msg );
		}
		break;
	}
	default:
		AnnounceMenu();
		break;
	}
}

// --- Menübillentyűk: bind + képkockánkénti polling -------------------------
// A Source főmenü/GameUI felületén a bindelt konzolparancsok nem jutnak
// el a klienshez (ezért nem működött az F2 a főmenüben), játékon belül
// viszont a bind működik. Ezért a menübillentyűket (a felhasználói
// kiosztás szerint, alapból F2/F3/F4/F5) minden képkockán lekérdezzük
// az IInputSystemmel is, és a két út közös dispatcherbe fut: ugyanaz a
// fizikai lenyomás a poll-tick alapján csak egyszer hajtódik végre
// (shared/menu_key_poll.h), akár a polling, akár a bind érkezik előbb.
// A bindokat szándékosan meghagyjuk: ha a polling valamiért nem futna
// (pl. eltérő motorág), játékon belül továbbra is működik a menü.
enum MenuKeyAction
{
	MENU_KEY_OPEN = 0,
	MENU_KEY_NEXT,
	MENU_KEY_SELECT,
	MENU_KEY_BACK,
	MENU_KEY_COUNT
};

static const char *s_menuKeyCommands[MENU_KEY_COUNT] =
{
	"accessmod_menu",
	"accessmod_menu_next",
	"accessmod_menu_select",
	"accessmod_menu_back"
};

static int s_lastMenuPressedTick[MENU_KEY_COUNT] = { 0, 0, 0, 0 };
static bool s_menuKeysSynced = false;
// Nyitott menüben a fel/le nyíl, Enter és Escape is navigál (a
// felhasználó természetes módon a nyilakkal próbálkozik). Ezeket is
// pollinggal figyeljük, lenyomás-tick alapú élérzékeléssel.
static int s_lastNavPressedTick[4] = { 0, 0, 0, 0 }; // fel, le, Enter, Escape

// Induláskori automatikus menünyitás: a főmenüben az F2 bind nem jut
// el a klienshez, ezért a bemondott menü a betöltési üzenet után,
// rövid késleltetéssel magától megnyílik és bemondódik. Így az új
// játék választásához nem kell F2-t nyomni; F3/F4/F5 pollinggal megy.
static bool s_autoOpenPending = false;
static float s_autoOpenDelay = 0.0f;
static float s_autoOpenWaited = 0.0f; // beszédre várakozás felső korláttal

// A kiosztásban szereplő billentyűnév ButtonCode-ra fordítása. A
// SHIFT/CTRL/ALT gyűjtőnevek mindkét oldali billentyűt jelentik.
static int ResolveMenuKeyCodes( int menuAction, ButtonCode_t codes[2] )
{
	int action = AccessModKeys::FindAction( s_menuKeyCommands[menuAction] );
	std::string key = action >= 0 ? s_keys.KeyFor( action ) : "";
	if ( key.empty() || !g_pInputSystem )
		return 0;
	if ( key == "SHIFT" )
	{
		codes[0] = KEY_LSHIFT; codes[1] = KEY_RSHIFT; return 2;
	}
	if ( key == "CTRL" )
	{
		codes[0] = KEY_LCONTROL; codes[1] = KEY_RCONTROL; return 2;
	}
	if ( key == "ALT" )
	{
		codes[0] = KEY_LALT; codes[1] = KEY_RALT; return 2;
	}
	ButtonCode_t code = g_pInputSystem->StringToButtonCode( key.c_str() );
	if ( code == BUTTON_CODE_INVALID || code == KEY_NONE )
	{
		// Tartalék az F-billentyűkre és betűkre/számokra, ha a név
		// feloldása motoráganként eltérne.
		if ( key.size() >= 2 && key[0] == 'F' &&
			key[1] >= '1' && key[1] <= '9' )
		{
			int fn = atoi( key.c_str() + 1 );
			if ( fn >= 1 && fn <= 12 )
				code = (ButtonCode_t)( KEY_F1 + fn - 1 );
		}
		else if ( key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z' )
			code = (ButtonCode_t)( KEY_A + key[0] - 'A' );
		else if ( key.size() == 1 && key[0] >= '0' && key[0] <= '9' )
			code = (ButtonCode_t)( KEY_0 + key[0] - '0' );
	}
	if ( code == BUTTON_CODE_INVALID || code == KEY_NONE )
		return 0;
	codes[0] = code;
	return 1;
}

static int MenuKeyPressedTick( int menuAction )
{
	ButtonCode_t codes[2];
	int n = ResolveMenuKeyCodes( menuAction, codes );
	int tick = 0;
	for ( int i = 0; i < n; ++i )
	{
		int t = g_pInputSystem->GetButtonPressedTick( codes[i] );
		if ( t > tick )
			tick = t;
	}
	return tick;
}

// Teljes bemondás menünyitáskor: cím, sorszám, aktuális elem és a
// navigációs billentyűk, hogy a felhasználó azonnal tudja, hogyan
// lépjen tovább (nyilak/Enter/Escape és F3/F4/F5 egyaránt működik).
static void AnnounceMenuOpen()
{
	std::string nextKey = AccessModKeys::KeyNameHu(
		s_keys.KeyFor( AccessModKeys::FindAction( "accessmod_menu_next" ) ) );
	std::string selectKey = AccessModKeys::KeyNameHu(
		s_keys.KeyFor( AccessModKeys::FindAction( "accessmod_menu_select" ) ) );
	std::string backKey = AccessModKeys::KeyNameHu(
		s_keys.KeyFor( AccessModKeys::FindAction( "accessmod_menu_back" ) ) );
	std::string text = s_menu.AnnounceText() +
		". Navigáció: fel és le nyíl, vagy " + nextKey +
		" billentyű. Kiválasztás: Enter, vagy " + selectKey +
		". Vissza: Escape, vagy " + backKey + ".";
	AccessModLog::Write( "Menu megnyitas bemondasa: %s", text.c_str() );
	AccessModSpeech::Speak( text, AccessModSpeechQueue::PRIO_RESPONSE, true );
}

static void ExecuteMenuKeyAction( int menuAction )
{
	switch ( menuAction )
	{
	case MENU_KEY_OPEN:
		s_autoOpenPending = false;
		s_menu.Open();
		AnnounceMenuOpen();
		AccessModLog::Write( "Menu megnyitva (bemondott menu)." );
		break;
	case MENU_KEY_NEXT:
		if ( s_menu.IsOpen() ) { s_menu.Move( 1 ); AnnounceMenu(); }
		break;
	case MENU_KEY_SELECT:
		if ( s_menu.IsOpen() ) ExecuteMenuAction( s_menu.Select() );
		break;
	case MENU_KEY_BACK:
		if ( s_menu.IsOpen() && s_menu.IsKeysChoiceLevel() )
		{
			// Döntési szinten a Vissza „mégse" döntés.
			using namespace AccessModMenu;
			Action a;
			a.type = s_menu.GetLevel() == LEVEL_KEYS_CONFLICT
				? ACTION_KEYS_CONFLICT_CHOICE : ACTION_KEYS_NVDA_CHOICE;
			a.setting = "cancel";
			ExecuteMenuAction( a );
			break;
		}
		if ( s_menu.IsOpen() )
		{
			s_menu.Back();
			if ( s_menu.IsOpen() )
				AnnounceMenu();
			else
				SpeakIfEnabled( "Menü bezárva.", AccessModSpeechQueue::PRIO_RESPONSE, true );
		}
		break;
	}
}

// Közös belépési pont a bind és a polling számára. pressedTick: a
// lenyomás poll-tickje (bindnál az aktuális billentyűé, pollingnál az
// észlelt lenyomásé); kézzel beírt parancsnál régi tick érkezik, azt a
// dedupe nem szűri.
static void HandleMenuKeyAction( int menuAction, const char *source,
	int pressedTick )
{
	if ( s_capturingKey )
		return; // rögzítés alatt minden billentyű az új billentyű lehet
	int pollTick = g_pInputSystem ? g_pInputSystem->GetPollTick() : 0;
	if ( AccessModMenuKeys::IsSamePressDuplicate( pressedTick,
			s_lastMenuPressedTick[menuAction], pollTick ) )
	{
		AccessModLog::Write(
			"Menubillentyu duplikatum kiszurve: parancs=%s forras=%s tick=%d",
			s_menuKeyCommands[menuAction], source, pressedTick );
		return;
	}
	if ( pressedTick > 0 )
		s_lastMenuPressedTick[menuAction] = pressedTick;
	AccessModLog::Write( "Menubillentyu: parancs=%s forras=%s tick=%d menu_nyitva=%d",
		s_menuKeyCommands[menuAction], source, pressedTick,
		s_menu.IsOpen() ? 1 : 0 );
	ExecuteMenuKeyAction( menuAction );
}

static void CC_Menu()
{
	HandleMenuKeyAction( MENU_KEY_OPEN, "bind/parancs",
		MenuKeyPressedTick( MENU_KEY_OPEN ) );
}
static ConCommand accessmod_menu( "accessmod_menu", CC_Menu,
	"Bemondott AccessMod menü megnyitása (játékválasztás: HL2, Episode One, Episode Two)" );

static void CC_MenuNext()
{
	HandleMenuKeyAction( MENU_KEY_NEXT, "bind/parancs",
		MenuKeyPressedTick( MENU_KEY_NEXT ) );
}
static ConCommand accessmod_menu_next( "accessmod_menu_next", CC_MenuNext, "Menü: következő elem" );

static void CC_MenuPrev() { if ( s_capturingKey ) return; if ( s_menu.IsOpen() ) { s_menu.Move( -1 ); AnnounceMenu(); } }
static ConCommand accessmod_menu_prev( "accessmod_menu_prev", CC_MenuPrev, "Menü: előző elem" );

static void CC_MenuSelect()
{
	HandleMenuKeyAction( MENU_KEY_SELECT, "bind/parancs",
		MenuKeyPressedTick( MENU_KEY_SELECT ) );
}
static ConCommand accessmod_menu_select( "accessmod_menu_select", CC_MenuSelect, "Menü: aktuális elem kiválasztása" );

static void CC_MenuBack()
{
	HandleMenuKeyAction( MENU_KEY_BACK, "bind/parancs",
		MenuKeyPressedTick( MENU_KEY_BACK ) );
}
static ConCommand accessmod_menu_back( "accessmod_menu_back", CC_MenuBack, "Menü: vissza vagy bezárás" );

// Képkockánkénti menübillentyű-lekérdezés: így a bemondott menü a
// főmenüben (GameUI) is megnyitható és kezelhető, ahol a bindelt
// parancsok nem jutnak el a klienshez. A billentyűk a felhasználói
// kiosztást követik, átkötés után azonnal az új billentyű érvényes.
static void SyncNavKeyTicks()
{
	if ( !g_pInputSystem )
		return;
	s_lastNavPressedTick[0] = g_pInputSystem->GetButtonPressedTick( KEY_UP );
	s_lastNavPressedTick[1] = g_pInputSystem->GetButtonPressedTick( KEY_DOWN );
	s_lastNavPressedTick[2] = g_pInputSystem->GetButtonPressedTick( KEY_ENTER );
	s_lastNavPressedTick[3] = g_pInputSystem->GetButtonPressedTick( KEY_ESCAPE );
}

// Fel/le nyíl, Enter, Escape nyitott bemondott menüben. Zárt menünél
// csak szinkronizálunk, hogy egy korábbi lenyomás a menü megnyitásakor
// ne lépjen azonnal tovább.
static void UpdateNavKeys()
{
	if ( !g_pInputSystem )
		return;
	if ( !s_menu.IsOpen() )
	{
		SyncNavKeyTicks();
		return;
	}
	static const ButtonCode_t codes[4] =
		{ KEY_UP, KEY_DOWN, KEY_ENTER, KEY_ESCAPE };
	static const char *names[4] = { "fel nyil", "le nyil", "Enter", "Escape" };
	for ( int i = 0; i < 4; ++i )
	{
		int pressedTick = g_pInputSystem->GetButtonPressedTick( codes[i] );
		if ( !AccessModMenuKeys::IsNewPress( pressedTick,
				s_lastNavPressedTick[i] ) )
			continue;
		s_lastNavPressedTick[i] = pressedTick;
		AccessModLog::Write( "Menu navigacio billentyu: %s tick=%d",
			names[i], pressedTick );
		if ( i == 0 )
		{
			s_menu.Move( -1 );
			AnnounceMenu();
		}
		else if ( i == 1 )
		{
			s_menu.Move( 1 );
			AnnounceMenu();
		}
		else if ( i == 2 )
		{
			ExecuteMenuAction( s_menu.Select() );
		}
		else
		{
			ExecuteMenuKeyAction( MENU_KEY_BACK );
		}
		if ( !s_menu.IsOpen() )
		{
			SyncNavKeyTicks();
			break;
		}
	}
}

static void UpdateMenuKeys()
{
	if ( !g_pInputSystem || !s_initialized )
		return;
	if ( s_capturingKey )
	{
		// Rögzítés alatt nem aktiválunk menüt, és a lenyomásokat
		// „kezeltnek" jelöljük, hogy a rögzített billentyű a
		// rögzítés vége után se süsse el azonnal a menüakciót.
		for ( int i = 0; i < MENU_KEY_COUNT; ++i )
			s_lastMenuPressedTick[i] = MenuKeyPressedTick( i );
		SyncNavKeyTicks();
		return;
	}
	if ( !s_menuKeysSynced )
	{
		// Első lekérdezés: a korábbi lenyomásokat nem játsszuk le,
		// csak naplózzuk a figyelt billentyűket diagnosztikához.
		s_menuKeysSynced = true;
		for ( int i = 0; i < MENU_KEY_COUNT; ++i )
		{
			s_lastMenuPressedTick[i] = MenuKeyPressedTick( i );
			int action = AccessModKeys::FindAction( s_menuKeyCommands[i] );
			std::string key = action >= 0 ? s_keys.KeyFor( action ) : "";
			ButtonCode_t codes[2];
			int n = ResolveMenuKeyCodes( i, codes );
			AccessModLog::Write(
				"Menubillentyu polling aktiv: parancs=%s billentyu=%s feloldva=%d",
				s_menuKeyCommands[i], key.empty() ? "(nincs)" : key.c_str(), n );
		}
		return;
	}
	for ( int i = 0; i < MENU_KEY_COUNT; ++i )
	{
		int pressedTick = MenuKeyPressedTick( i );
		if ( AccessModMenuKeys::IsNewPress( pressedTick,
				s_lastMenuPressedTick[i] ) )
		{
			int action = AccessModKeys::FindAction( s_menuKeyCommands[i] );
			std::string key = action >= 0 ? s_keys.KeyFor( action ) : "";
			AccessModLog::Write(
				"Menubillentyu eszlelve pollinggal: parancs=%s billentyu=%s tick=%d",
				s_menuKeyCommands[i], key.c_str(), pressedTick );
			HandleMenuKeyAction( i, "polling", pressedTick );
		}
	}
	UpdateNavKeys();
}

static void CC_Keys() { s_autoOpenPending = false; s_menu.SetKeyLayout( &s_keys ); s_menu.OpenKeys(); AnnounceMenu(); }
static ConCommand accessmod_keys( "accessmod_keys", CC_Keys,
	"Bemondott billentyűbeállítás megnyitása" );

static void CC_KeysExport( const CCommand &args )
{
	std::string fileName = SanitizeProfileName( args.ArgC() > 1 ? args[1] : NULL );
	if ( SaveKeyProfile( fileName ) )
	{
		std::string msg = "Billentyűkiosztás exportálva a cfg mappába: " + fileName +
			". Ez a fájl megosztható és biztonsági mentésként is használható.";
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
	else
	{
		SpeakIfEnabled( "Az exportálás nem sikerült, a fájl nem írható.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
}
static ConCommand accessmod_keys_export( "accessmod_keys_export", CC_KeysExport,
	"Billentyűkiosztás exportálása cfg fájlba (cfg mappa)" );

static void CC_KeysImport( const CCommand &args )
{
	std::string fileName = SanitizeProfileName( args.ArgC() > 1 ? args[1] : NULL );
	std::string text;
	if ( !ReadTextFile( KeyProfilePath( fileName ), text ) )
	{
		std::string msg = "Nem találom a fájlt a cfg mappában: " + fileName;
		SpeakIfEnabled( msg, AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	int ignored = 0;
	int applied = s_keys.ParseCfg( text, &ignored );
	ApplyKeyLayout();
	SaveKeyProfile();
	char buf[384];
	snprintf( buf, sizeof( buf ),
		"Billentyűkiosztás importálva: %d hozzárendelés átvéve, %d ismeretlen sor kihagyva. A kiosztás elmentve.",
		applied, ignored );
	SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_RESPONSE, true );
	AccessModLog::Write( "Billentyukiosztas importalva: %s (%d atvetve, %d kihagyva)",
		fileName.c_str(), applied, ignored );
}
static ConCommand accessmod_keys_import( "accessmod_keys_import", CC_KeysImport,
	"Billentyűkiosztás importálása cfg fájlból (cfg mappa)" );

// Automatikus menünyitás induláskor (lásd s_autoOpenPending). A
// késleltetés a betöltési bemondás után jár le; ha a felhasználó
// addig kézzel megnyitotta a menüt, nem nyitjuk újra.
static void UpdateAutoOpenMenu( float frametime )
{
	if ( !s_autoOpenPending || !s_initialized )
		return;
	if ( s_menu.IsOpen() )
	{
		s_autoOpenPending = false;
		return;
	}
	s_autoOpenDelay -= frametime;
	if ( s_autoOpenDelay > 0.0f )
		return;
	// A betöltési bemondást nem szakítjuk meg: megvárjuk, amíg a
	// képernyőolvasó befejezi és a beszédsor kiürül (felső korlát:
	// 15 másodperc, ha az IsSpeaking jelzés megbízhatatlan lenne).
	if ( ( AccessModSpeech::IsSpeaking() || AccessModSpeech::HasPending() ) &&
		s_autoOpenWaited < 15.0f )
	{
		s_autoOpenWaited += frametime;
		return;
	}
	s_autoOpenPending = false;
	s_menu.Open();
	AccessModLog::Write( "Menu automatikusan megnyitva indulas utan." );
	std::string nextKey = AccessModKeys::KeyNameHu(
		s_keys.KeyFor( AccessModKeys::FindAction( "accessmod_menu_next" ) ) );
	std::string selectKey = AccessModKeys::KeyNameHu(
		s_keys.KeyFor( AccessModKeys::FindAction( "accessmod_menu_select" ) ) );
	std::string backKey = AccessModKeys::KeyNameHu(
		s_keys.KeyFor( AccessModKeys::FindAction( "accessmod_menu_back" ) ) );
	std::string text = s_menu.AnnounceText() +
		". Navigáció: fel és le nyíl, vagy " + nextKey +
		" billentyű. Kiválasztás: Enter, vagy " + selectKey +
		". Vissza: Escape, vagy " + backKey +
		". Új játékhoz lépj a Játékválasztás pontra, és válaszd ki.";
	AccessModLog::Write( "Automatikus menu bemondasa beszédre: %s", text.c_str() );
	// interrupt=false: a menü bemondása sorba áll a betöltési üzenet
	// mögé, nem vágja el azt.
	AccessModSpeech::Speak( text, AccessModSpeechQueue::PRIO_RESPONSE, false );
}

// --- Képkockánkénti frissítés ----------------------------------------------
class CAccessModClientSystem : public CAutoGameSystemPerFrame
{
public:
	virtual void Update( float frametime )
	{
		AccessModSpeech::Update();
		AccessModMission::Update();
		UpdateHealthWarnings();
		UpdateTargeting();
		UpdateNavigation();
		UpdateMenuKeys();
		UpdateMapLoadWatch( frametime );
		UpdateAutoOpenMenu( frametime );
		UpdateKeyCapture();
	}
};
static CAccessModClientSystem s_accessModSystem;

void AccessMod_ClientInit()
{
	if ( s_initialized )
		return;
	s_initialized = true;

	s_gameDir = engine ? engine->GetGameDirectory() : ".";
	AccessModLog::Init( s_gameDir.c_str(), "accessmod_client.log" );
	AccessModLog::Write( "AccessMod kliens inicializalas. Verzió: %s. Mod mappa: %s",
		AccessModVersion::Current(), s_gameDir.c_str() );

	// 0.10.2: indulasi vedelmek es lepesenkenti naplo. A 0.10.1
	// indulas kori kilepes oka naplo nelkul nem volt behatarolhato;
	// minden lepes elott/utan naplozunk, hogy a kovetkezo naplo
	// pontosan megmutassa, hol allt meg az inicializalas.
	if ( usermessages )
	{
		usermessages->HookMessage( "Battery", __MsgFunc_AccessModBattery );
		usermessages->HookMessage( "AccessModScene", __MsgFunc_AccessModScene );
		usermessages->HookMessage( "AccessModTargets", __MsgFunc_AccessModTargets );
		usermessages->HookMessage( "AccessModScan", __MsgFunc_AccessModScan );
		usermessages->HookMessage( "AccessModNavPath", __MsgFunc_AccessModNavPath );
		AccessModLog::Write( "Indulas: usermessage hookok kesz." );
	}
	else
		AccessModLog::Write( "Indulas: usermessages interfesz NULL, hookok kihagyva." );

	AccessModLog::Write( "Indulas: beszed inicializalas kezdodik." );
	bool speechOk = AccessModSpeech::Init( s_gameDir.c_str() );
	AccessModLog::Write( "Indulas: beszed inicializalas kesz, eredmeny=%d.", speechOk ? 1 : 0 );
	if ( speechOk )
	{
		std::string reader = AccessModSpeech::ScreenReaderName();
		std::string text = std::string( "AccessMod " ) + AccessModVersion::Current() + " betöltve.";
		if ( !reader.empty() )
			text += " Képernyőolvasó észlelve: " + reader + ".";
		else
			text += " Képernyőolvasó nem észlelhető, tartalék hangot használok.";
		text += " A bemondott menü néhány másodperc múlva automatikusan megnyílik.";
		AccessModLog::Write( "Indulasi bemondas beszédre: %s", text.c_str() );
		SpeakIfEnabled( text, AccessModSpeechQueue::PRIO_STATUS, false );
	}
	else
	{
		Warning( "[AccessMod] A beszéd nem elérhető, részletek az accessmod_client.log fájlban.\n" );
	}

	// A bemondott menü automatikus megnyitása a betöltési üzenet után,
	// hogy a főmenüben F2 nélkül is lehessen új játékot választani.
	s_autoOpenPending = true;
	s_autoOpenDelay = 3.5f;
	s_autoOpenWaited = 0.0f;

	// 0.11.1: konzervativ audio-elotoltes a kesve erkezo jatekhangok
	// ellen. Kulon fajl, mert a telepito a felhasznaloi accessmod.cfg-t
	// megorzi; az accessmod.cfg ezutan fut, igy a felhasznalo felulirhatja.
	AccessModLog::Write( "Indulas: accessmod_audio.cfg futtatasa." );
	ExecClientCmd( "exec accessmod_audio.cfg", true );
	AccessModLog::Write( "Indulas: accessmod.cfg futtatasa." );
	ExecClientCmd( "exec accessmod.cfg", true );
	AccessModLog::Write( "Indulas: accessmod.cfg kesz." );
	// Automission alapból ki (kézi mód); csak mentett beállítás
	// kapcsolhatja be, induláskor sosem indul magától.
	if ( accessmod_automission.GetBool() )
		s_autoMission.SetEnabled( true );
	// Csendes frissítésellenőrzés: csak új verzió esetén szól, és
	// akkor is csak értesít; telepíteni a felhasználó dönt.
	AccessModLog::Write( "Indulas: frissitesellenorzes." );
	CheckForUpdate( false );
	// Felhasználói billentyűprofil: az alapértelmezett kötések után
	// töltődik, így a saját kiosztás érvényesül.
	AccessModLog::Write( "Indulas: billentyuprofil betoltese." );
	LoadKeyProfile();
	AccessModLog::Write( "Indulas: kliens inicializalas teljesen kesz." );
}

void AccessMod_ClientShutdown()
{
	StopAutoFire();
	StopNavMovement();
	s_nav.Reset();
	s_navFollow = false;
	StopAutomission( "kliens leállítása.", false );
	s_mapWatch.Clear();
	AccessModLog::Write( "AccessMod kliens leallitas." );
	AccessModSpeech::Shutdown();
	s_initialized = false;
}

void AccessMod_ClientLevelInit( const char *pMapName )
{
	AccessModLog::Write( "Palya betoltese: %s", pMapName ? pMapName : "?" );
	s_currentMap = pMapName ? pMapName : "";
	if ( s_mapWatch.LevelLoaded( pMapName ? pMapName : "" ) )
		AccessModLog::Write( "Palyabetoltes sikeres: %s", pMapName );
	s_armor = -1;
	s_healthMonitor.Reset();
	StopAutoFire();
	s_targetSelector.Reset();
	s_reloadMonitor.Reset();
	s_pendingTargetCycle = 0;
	StopNavMovement();
	s_nav.Reset();
	s_navFollow = false;
	s_scanner.Reset();
	s_pendingScanAction = -1;
	// Térképváltás (pl. Alyx mentése, d1_trainstation_04 -> 05):
	// minden függő kérés és kiválasztás érvénytelen az új pályán.
	s_selectedScanId = -1;
	s_useCheckAt = -100.0f;
	s_useKeyWasDown = false;
	s_actionRunner.Stop();
	s_pendingMissionNav = false;
	s_obstacleRequestTime = -100.0f;
	s_diagnoseRequestTime = -100.0f;
	if ( s_autoMission.Running() )
	{
		s_autoMission.OnMapChange();
		s_autoMissionPendingStart = true;
		s_autoMissionStepActive = false;
		s_autoMissionStartDelay = 2.0f;
		AccessModLog::Write( "Automission folytatodik az uj palyan." );
	}
	AccessModLog::Write( "Terkevaltas: fuggoben levo keresek es "
		"kivalasztas torolve." );
	AccessModMission::LoadForMap( s_gameDir.c_str(),
		s_currentMap.c_str() );
	AccessModSceneGuide::LoadForMap( s_gameDir.c_str(),
		s_currentMap.c_str() );
	char buf[384];
	AccessModCampaign::Campaign campaign = AccessModCampaign::Detect( pMapName );
	if ( campaign != AccessModCampaign::CAMPAIGN_UNKNOWN )
		snprintf( buf, sizeof( buf ), "%s. Pálya betöltve: %s.",
			AccessModCampaign::NameHu( campaign ), pMapName ? pMapName : "ismeretlen" );
	else
		snprintf( buf, sizeof( buf ), "Pálya betöltve: %s.", pMapName ? pMapName : "ismeretlen" );
	SpeakIfEnabled( buf, AccessModSpeechQueue::PRIO_STATUS, false );
	if ( AccessModMission::HasSteps() )
	{
		AccessModMission::AnnounceCurrent( true );
		SpeakIfEnabled( s_autoMission.Running()
			? "Automission fut: folytatom a következő "
				"küldetésponttal. G újraindításával leállíthatod."
			: "Odavezetéshez nyomd meg a G billentyűt. "
				"Jelenet alatt a mozgás szünetel, utána folytatódik.",
			AccessModSpeechQueue::PRIO_STATUS, false );
	}
}
