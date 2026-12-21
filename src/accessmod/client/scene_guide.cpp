#include "cbase.h"
#include "scene_guide.h"
#include "speech.h"
#include "mission_guide.h"
#include "../shared/accessmod_log.h"
#include "../shared/campaign.h"
#include "../shared/scene_monitor.h"
#include "convar.h"
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

// --- Beállítások ------------------------------------------------------------
// accessmod_scene_announce: 0 = ki, 1 = csak adatbázisban ismert, fontos
// jelenetek (alap), 2 = minden koreografált jelenet (annotációhoz).
static ConVar accessmod_scene_announce( "accessmod_scene_announce", "1", FCVAR_ARCHIVE,
	"Átvezető jelenetek jelzése: 0=ki, 1=csak ismert fontos jelenetek, 2=minden jelenet" );
static ConVar accessmod_scene_narration( "accessmod_scene_narration", "1", FCVAR_ARCHIVE,
	"Jelenetleírás (mi történik, ki beszél) bemondása a jelenet elején" );
static ConVar accessmod_scene_speakers( "accessmod_scene_speakers", "1", FCVAR_ARCHIVE,
	"Beszélő bemondása jelenet közben, beszélő váltásakor" );
static ConVar accessmod_scene_pause_guidance( "accessmod_scene_pause_guidance", "1", FCVAR_ARCHIVE,
	"Automatikus odavezetés és lépésváltás szüneteltetése jelenet alatt" );

struct SceneEntry
{
	std::string id;
	std::string title;          // pl. "G-Man bevezetője"
	std::string description;    // mi történik a jelenetben, magyarul
	std::string speakers;       // ki(k) beszélnek, pl. "G-Man"
	std::string dialogue;       // párbeszéd összefoglalása / fontos sorok
	std::string playerAction;   // mit tegyen a játékos közben
	std::string after;          // mi a feladat a jelenet után
	std::string durationHint;   // pl. "kb. fél perc"
	std::string matchEntity;    // entitásnév (pontos illesztés)
	std::string matchSceneFile; // koreografiafájl (pontos illesztés)
	std::string matchSceneContains; // koreografiafájl részlete (részleges illesztés)
	bool major;                 // fontos, bemondandó jelenet
	SceneEntry() : major( true ) {}
};

static std::vector<SceneEntry> s_entries;
static std::vector<std::string> s_announcedSceneIds;
static AccessModScene::Monitor s_monitor;
static std::string s_mapName;
static std::string s_lastDescription; // ismétléshez (J billentyű)
static bool s_lastWasTest = false;

// Idézőjeles token-olvasó, ugyanaz a formátum, mint a küldetéslépéseknél.
static std::vector<std::string> Tokenize( const std::string &content )
{
	std::vector<std::string> tokens;
	size_t i = 0;
	while ( i < content.size() )
	{
		char c = content[i];
		if ( c == '/' && i + 1 < content.size() && content[i + 1] == '/' )
		{
			while ( i < content.size() && content[i] != '\n' ) ++i;
		}
		else if ( c == '"' )
		{
			std::string tok;
			++i;
			while ( i < content.size() && content[i] != '"' )
			{
				if ( content[i] == '\\' && i + 1 < content.size() )
					++i;
				tok += content[i++];
			}
			++i;
			tokens.push_back( tok );
		}
		else if ( c == '{' || c == '}' )
		{
			tokens.push_back( std::string( 1, c ) );
			++i;
		}
		else
		{
			++i;
		}
	}
	return tokens;
}

void AccessModSceneGuide::LoadForMap( const char *pGameDir, const char *pMapName )
{
	s_entries.clear();
	s_announcedSceneIds.clear();
	s_monitor.Reset();
	s_lastDescription.clear();
	s_lastWasTest = false;
	s_mapName = pMapName ? pMapName : "";

	std::string path = pGameDir ? pGameDir : ".";
	if ( !path.empty() && path[path.size() - 1] != '\\' && path[path.size() - 1] != '/' )
		path += "\\";
	path += "resource\\accessmod\\scenes\\";

	// Kampányonkénti adatbázis, mint a küldetésútmutatónál:
	// scenes\hl2\<pálya>.txt, scenes\ep1\<pálya>.txt, scenes\ep2\<pálya>.txt.
	AccessModCampaign::Campaign campaign = AccessModCampaign::Detect( s_mapName.c_str() );
	std::string campaignPath = path;
	const char *folder = AccessModCampaign::Folder( campaign );
	if ( folder[0] )
	{
		campaignPath += folder;
		campaignPath += "\\";
	}
	campaignPath += s_mapName;
	campaignPath += ".txt";

	std::ifstream in( campaignPath.c_str(), std::ios::binary );
	if ( !in )
	{
		AccessModLog::Write( "Jelenetadatbazis nem talalhato: %s", campaignPath.c_str() );
		return;
	}
	std::stringstream ss;
	ss << in.rdbuf();
	std::vector<std::string> tok = Tokenize( ss.str() );

	for ( size_t i = 0; i < tok.size(); ++i )
	{
		if ( tok[i] != "scene" )
			continue;
		SceneEntry entry;
		size_t j = i + 1;
		if ( j < tok.size() && tok[j] == "{" )
			++j;
		for ( ; j + 1 < tok.size() && tok[j] != "}"; j += 2 )
		{
			const std::string &k = tok[j];
			const std::string &v = tok[j + 1];
			if ( k == "id" ) entry.id = v;
			else if ( k == "title" ) entry.title = v;
			else if ( k == "description" ) entry.description = v;
			else if ( k == "speakers" ) entry.speakers = v;
			else if ( k == "dialogue" ) entry.dialogue = v;
			else if ( k == "player_action" ) entry.playerAction = v;
			else if ( k == "after" ) entry.after = v;
			else if ( k == "duration_hint" ) entry.durationHint = v;
			else if ( k == "match_entity" ) entry.matchEntity = v;
			else if ( k == "match_scene_file" ) entry.matchSceneFile = v;
			else if ( k == "match_scene_contains" ) entry.matchSceneContains = v;
			else if ( k == "major" ) entry.major = ( v == "1" || v == "true" );
		}
		i = j;
		if ( !entry.title.empty() || !entry.description.empty() )
			s_entries.push_back( entry );
	}

	AccessModLog::Write( "Jelenetadatbazis betoltve: palya=%s, jelenetek=%d",
		s_mapName.c_str(), (int)s_entries.size() );
}

// Illesztés az adatbázishoz: entitásnév pontosan, koreografiafájl
// pontosan, vagy koreografiafájl-részlet. A pontos illesztés erősebb.
static const SceneEntry *FindEntry( const std::string &entityName,
	const std::string &sceneFile )
{
	const SceneEntry *partial = NULL;
	for ( size_t i = 0; i < s_entries.size(); ++i )
	{
		const SceneEntry &e = s_entries[i];
		if ( !e.matchEntity.empty() && e.matchEntity == entityName )
			return &e;
		if ( !e.matchSceneFile.empty() &&
			AccessModScene::ContainsNoCase( sceneFile, e.matchSceneFile ) &&
			sceneFile.size() == e.matchSceneFile.size() )
			return &e;
		if ( !partial && !e.matchSceneContains.empty() &&
			AccessModScene::ContainsNoCase( sceneFile, e.matchSceneContains ) )
			partial = &e;
	}
	return partial;
}

// Beszélő magyar neve osztálynév alapján; ismeretlennél a nyers név.
static std::string ActorNameHu( const std::string &actorClass,
	const std::string &actorName )
{
	if ( actorClass == "npc_alyx" ) return "Alyx";
	if ( actorClass == "npc_dog" ) return "Dog";
	if ( actorClass == "npc_gman" ) return "G-Man";
	if ( actorClass == "npc_barney" ) return "Barney";
	if ( actorClass == "npc_breen" ) return "Dr. Breen";
	if ( actorClass == "npc_kleiner" ) return "Dr. Kleiner";
	if ( actorClass == "npc_eli" ) return "Eli";
	if ( actorClass == "npc_mossman" ) return "Dr. Mossman";
	if ( actorClass == "npc_vortigaunt" ) return "vortigaunt";
	if ( actorClass == "npc_citizen" ) return "egy polgár";
	if ( actorClass == "npc_magnusson" ) return "Dr. Magnusson";
	if ( actorClass == "npc_metropolice" ) return "egy civilvédelem-katona";
	if ( actorClass == "npc_combine_s" ) return "egy Combine-katona";
	if ( !actorName.empty() ) return actorName;
	if ( !actorClass.empty() ) return actorClass;
	return "valaki";
}

static std::string ComposeStartText( const SceneEntry *entry,
	const std::string &entityName, const std::string &sceneFile )
{
	std::string text = "Jelenet kezdődik";
	if ( entry && !entry->title.empty() )
		text += ": " + entry->title;
	text += ".";
	if ( accessmod_scene_narration.GetBool() && entry )
	{
		if ( !entry->description.empty() )
			text += " " + entry->description;
		if ( !entry->speakers.empty() )
			text += " Beszél: " + entry->speakers + ".";
		if ( !entry->dialogue.empty() )
			text += " " + entry->dialogue;
		if ( !entry->durationHint.empty() )
			text += " A jelenet " + entry->durationHint + " tart.";
	}
	if ( entry && !entry->playerAction.empty() )
		text += " " + entry->playerAction;
	else
		text += " Maradj a közelben, és hallgasd végig. Az automatikus odavezetés a jelenet alatt szünetel.";
	if ( !entry )
	{
		// Ismeretlen jelenet csak annotációs módban mondódik be.
		text += " Ismeretlen jelenet, naplózva annotációhoz: ";
		text += entityName.empty() ? sceneFile : entityName;
		text += ".";
	}
	return text;
}

static std::string ComposeEndText( const SceneEntry *entry, bool canceled )
{
	std::string text = canceled ? "Jelenet megszakadt." : "Jelenet vége.";
	if ( entry && !entry->after.empty() )
	{
		text += " Új feladat: " + entry->after;
		return text;
	}
	const AccessModMissionStep *step = AccessModMission::CurrentStep();
	if ( step && !step->title.empty() )
	{
		text += " Új feladat: " + step->title + ".";
		if ( !step->instruction.empty() )
			text += " " + step->instruction;
	}
	return text;
}

void AccessModSceneGuide::HandleEvent( int type, const std::string &entityName,
	const std::string &sceneFile, const std::string &className,
	const std::string &actorClass, const std::string &actorName,
	const std::string &soundName, bool canceled )
{
	s_monitor.Configure( accessmod_scene_announce.GetInt(),
		accessmod_scene_pause_guidance.GetBool() );
	std::string key = AccessModScene::MakeKey( entityName, sceneFile );
	double now = gpGlobals ? gpGlobals->curtime : 0.0;

	// Minden jelenetesemény naplózódik: ebből készül az adatbázis
	// pontosítása (entitásnév, koreografiafájl, beszélő, hangtoken).
	AccessModLog::Write( "Jelenetesemeny: tipus=%d osztaly=%s entitas=%s fajl=%s szereplo=%s/%s hang=%s megszakadt=%d",
		type, className.c_str(), entityName.c_str(), sceneFile.c_str(),
		actorClass.c_str(), actorName.c_str(), soundName.c_str(), canceled ? 1 : 0 );

	if ( type == AccessModScene::EVENT_START )
	{
		const SceneEntry *entry = FindEntry( entityName, sceneFile );
		bool background = AccessModScene::IsBackgroundScene( className, entityName, sceneFile );
		if ( !entry && !background )
		{
			// Szekvenciális tartalék (0.9.3): ha a koreografiafájl
			// neve egyik illesztőre sem illik (pl. Kleiner laborja),
			// sorrendben a következő, még be nem mondott fontos
			// jelenetet mondjuk be ezen a pályán, hogy ne maradjon
			// narráció nélkül a szakasz.
			for ( size_t i = 0; i < s_entries.size(); ++i )
			{
				if ( !s_entries[i].major )
					continue;
				bool seen = false;
				for ( size_t k = 0; k < s_announcedSceneIds.size(); ++k )
					if ( s_announcedSceneIds[k] == s_entries[i].id )
						seen = true;
				if ( !seen )
				{
					entry = &s_entries[i];
					AccessModLog::Write(
						"Jelenet szekvencialis tartalek: %s (entitas=%s fajl=%s)",
						entry->id.c_str(), entityName.c_str(),
						sceneFile.c_str() );
					break;
				}
			}
		}
		if ( entry )
			s_announcedSceneIds.push_back( entry->id );
		AccessModScene::Decision d = s_monitor.OnStart( key, entry != NULL,
			entry ? entry->major : true, background, now );
		if ( d.announce )
		{
			std::string text = ComposeStartText( entry, entityName, sceneFile );
			s_lastDescription = text;
			s_lastWasTest = false;
			AccessModSpeech::Speak( text, AccessModSpeechQueue::PRIO_STATUS, false );
		}
	}
	else if ( type == AccessModScene::EVENT_END )
	{
		const SceneEntry *entry = FindEntry( entityName, sceneFile );
		AccessModScene::Decision d = s_monitor.OnEnd( key, canceled, now );
		if ( d.announce )
		{
			std::string text = ComposeEndText( entry, canceled );
			s_lastDescription = text;
			s_lastWasTest = false;
			AccessModSpeech::Speak( text, AccessModSpeechQueue::PRIO_STATUS, false );
		}
	}
	else if ( type == AccessModScene::EVENT_SPEAK )
	{
		// Párbeszéd: a beszélőt mondjuk be váltáskor. A feliratszöveg
		// bemondása későbbi mérföldkő (closecaption fájl futásidejű
		// beolvasása a hangtoken alapján); a hangtoken már most
		// naplózódik az annotációhoz.
		if ( !accessmod_scene_speakers.GetBool() )
			return;
		std::string actorKey = actorClass + "|" + actorName;
		if ( s_monitor.OnSpeak( key, actorKey, now ) )
		{
			std::string text = ActorNameHu( actorClass, actorName ) + " beszél.";
			AccessModSpeech::Speak( text, AccessModSpeechQueue::PRIO_BACKGROUND, false );
		}
	}
}

void AccessModSceneGuide::AnnounceRepeat()
{
	if ( s_monitor.MajorSceneActive() && !s_lastDescription.empty() )
	{
		AccessModSpeech::Speak( std::string( "Jelenet folyamatban. " ) + s_lastDescription,
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
	else if ( !s_lastDescription.empty() )
	{
		AccessModSpeech::Speak( std::string( "Legutóbbi jelenet: " ) + s_lastDescription,
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
	else
	{
		AccessModSpeech::Speak( "Ezen a pályán még nem volt bemondott jelenet. A jelenetek automatikusan jelződnek, amikor elkezdődnek.",
			AccessModSpeechQueue::PRIO_RESPONSE, true );
	}
}

void AccessModSceneGuide::AnnounceTest()
{
	std::string text = "Jelenet kezdődik: tesztjelenet. Ez csak a jelenetjelzés kipróbálása, nem valódi jelenet. "
		"Beszél: Alyx. Maradj a közelben, és hallgasd végig. Az automatikus odavezetés a jelenet alatt szünetelne. "
		"Jelenet vége. Új feladat: folytasd a küldetést az F7 billentyűvel lekérdezhető instrukció szerint.";
	s_lastDescription = text;
	s_lastWasTest = true;
	AccessModSpeech::Speak( text, AccessModSpeechQueue::PRIO_RESPONSE, true );
}

bool AccessModSceneGuide::GuidancePaused()
{
	return s_monitor.GuidancePaused();
}

// --- Konzolparancsok --------------------------------------------------------
static void CC_SceneRepeat() { AccessModSceneGuide::AnnounceRepeat(); }
static ConCommand accessmod_scene_repeat( "accessmod_scene_repeat", CC_SceneRepeat,
	"Aktuális vagy legutóbbi jelenetleírás megismétlése" );

static void CC_SceneTest() { AccessModSceneGuide::AnnounceTest(); }
static ConCommand accessmod_scene_test( "accessmod_scene_test", CC_SceneTest,
	"Jelenetjelzés tesztbemondása valódi jelenet nélkül" );
