#include "cbase.h"
#include "mission_guide.h"
#include "scene_guide.h"
#include "speech.h"
#include "../shared/accessmod_log.h"
#include "../shared/campaign.h"
#include "c_baseplayer.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

static std::vector<AccessModMissionStep> s_steps;
static int s_current = -1;
static int s_hintLevel = 0;
static std::string s_mapName;

// Egyszerű idézőjeles token-olvasó a lépésfájlhoz:
//   "step" { "id" "x" "title" "..." ... }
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

void AccessModMission::LoadForMap( const char *pGameDir, const char *pMapName )
{
	s_steps.clear();
	s_current = -1;
	s_hintLevel = 0;
	s_mapName = pMapName ? pMapName : "";

	std::string path = pGameDir ? pGameDir : ".";
	if ( !path.empty() && path[path.size() - 1] != '\\' && path[path.size() - 1] != '/' )
		path += "\\";
	path += "resource\\accessmod\\missions\\";

	// Kampányonkénti adatbázis (egyesített Steam-kiadás, egy mod három
	// kampányra): missions\hl2\<pálya>.txt, missions\ep1\<pálya>.txt,
	// missions\ep2\<pálya>.txt. A kampányt a pályanév előtagja adja.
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
		// Visszafelé kompatibilitás: régi, kampány nélküli elhelyezés.
		std::string flatPath = path + s_mapName + ".txt";
		in.clear();
		in.open( flatPath.c_str(), std::ios::binary );
	}
	if ( !in )
	{
		AccessModLog::Write( "Kuldeteslepes-fajl nem talalhato: %s", path.c_str() );
		return;
	}
	std::stringstream ss;
	ss << in.rdbuf();
	std::vector<std::string> tok = Tokenize( ss.str() );

	for ( size_t i = 0; i < tok.size(); ++i )
	{
		if ( tok[i] != "step" )
			continue;
		AccessModMissionStep step;
		// "step" "{" kulcs ertek ... "}"
		size_t j = i + 1;
		if ( j < tok.size() && tok[j] == "{" )
			++j;
		for ( ; j + 1 < tok.size() && tok[j] != "}"; j += 2 )
		{
			const std::string &k = tok[j];
			const std::string &v = tok[j + 1];
			if ( k == "id" ) step.id = v;
			else if ( k == "title" ) step.title = v;
			else if ( k == "instruction" ) step.instruction = v;
			else if ( k == "hint1" ) step.hint1 = v;
			else if ( k == "hint2" ) step.hint2 = v;
			else if ( k == "hint3" ) step.hint3 = v;
			else if ( k == "action" ) step.action = v;
			else if ( k == "target_class" ) step.targetClass = v;
			else if ( k == "target_name" ) step.targetName = v;
			else if ( k == "radius" ) step.radius = (float)atof( v.c_str() );
			else if ( k == "combat" ) step.combat = ( v == "1" || v == "true" );
			else if ( k == "target_pos" )
			{
				if ( sscanf( v.c_str(), "%f %f %f", &step.targetPos[0], &step.targetPos[1], &step.targetPos[2] ) == 3 )
					step.hasTargetPos = true;
			}
		}
		i = j;
		if ( !step.title.empty() || !step.instruction.empty() )
			s_steps.push_back( step );
	}

	AccessModLog::Write( "Kuldeteslepesek betoltve: palya=%s, lepesek=%d", s_mapName.c_str(), (int)s_steps.size() );
	if ( !s_steps.empty() )
		s_current = 0;
}

bool AccessModMission::HasSteps() { return !s_steps.empty(); }

const AccessModMissionStep *AccessModMission::CurrentStep()
{
	if ( s_current < 0 || s_current >= (int)s_steps.size() )
		return NULL;
	return &s_steps[(size_t)s_current];
}

const AccessModMissionStep *AccessModMission::NextStepPeek()
{
	if ( s_current < 0 || s_current + 1 >= (int)s_steps.size() )
		return NULL;
	return &s_steps[(size_t)s_current + 1];
}

bool AccessModMission::HasNextStep() { return NextStepPeek() != NULL; }

void AccessModMission::AnnounceCurrent( bool withInstruction )
{
	const AccessModMissionStep *s = CurrentStep();
	if ( !s )
	{
		AccessModSpeech::Speak( "Ehhez a pályához még nincs küldetésútmutató.", AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	char buf[1024];
	snprintf( buf, sizeof( buf ), "Feladat %d/%d: %s", s_current + 1, (int)s_steps.size(), s->title.c_str() );
	std::string text = buf;
	if ( withInstruction && !s->instruction.empty() )
	{
		text += ". ";
		text += s->instruction;
	}
	if ( s->combat )
		text += " Figyelem: ebben a szakaszban harc következik. A harcsegítség a beállításokban kapcsolható.";
	AccessModSpeech::Speak( text, AccessModSpeechQueue::PRIO_RESPONSE, true );
	s_hintLevel = 0;
}

void AccessModMission::AnnounceHint()
{
	const AccessModMissionStep *s = CurrentStep();
	if ( !s )
	{
		AccessModSpeech::Speak( "Ehhez a pályához még nincs küldetésútmutató.", AccessModSpeechQueue::PRIO_RESPONSE, true );
		return;
	}
	++s_hintLevel;
	const std::string *hint = &s->hint1;
	if ( s_hintLevel == 2 ) hint = &s->hint2;
	else if ( s_hintLevel >= 3 ) hint = &s->hint3;
	if ( hint->empty() )
		hint = &s->instruction;
	char buf[128];
	snprintf( buf, sizeof( buf ), "Segítség, %d. szint: ", s_hintLevel > 3 ? 3 : s_hintLevel );
	AccessModSpeech::Speak( std::string( buf ) + *hint, AccessModSpeechQueue::PRIO_RESPONSE, true );
}

void AccessModMission::NextStep( bool manual )
{
	if ( s_steps.empty() )
		return;
	if ( s_current + 1 < (int)s_steps.size() )
	{
		++s_current;
		AccessModLog::Write( "Kuldeteslepes valtas (%s): %s", manual ? "kezi" : "automatikus", s_steps[(size_t)s_current].id.c_str() );
		AnnounceCurrent( true );
	}
	else
	{
		AccessModSpeech::Speak( "Ez volt az utolsó ismert feladat ezen a pályán.", AccessModSpeechQueue::PRIO_STATUS, false );
	}
}

void AccessModMission::PrevStep()
{
	if ( s_current > 0 )
	{
		--s_current;
		AnnounceCurrent( true );
	}
}

void AccessModMission::Update()
{
	// Átvezető jelenet alatt nincs automatikus lépésváltás: a jelenet
	// végén a mod bemondja az új feladatot, addig a játékos hallgat.
	// (A későbbi automatikus odavezetés ugyanezt a jelzést figyeli.)
	if ( AccessModSceneGuide::GuidancePaused() )
		return;
	const AccessModMissionStep *s = CurrentStep();
	if ( !s || !s->hasTargetPos )
		return;
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;
	Vector target( s->targetPos[0], s->targetPos[1], s->targetPos[2] );
	if ( pPlayer->GetAbsOrigin().DistTo( target ) <= s->radius )
		NextStep( false );
}
