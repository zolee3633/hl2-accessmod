#include "cbase.h"
#include "speech.h"
#include "../shared/accessmod_log.h"
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Tolk C API (dinamikusan betöltve, nem linkelve).
typedef void ( __cdecl *Tolk_Load_t )();
typedef bool ( __cdecl *Tolk_IsLoaded_t )();
typedef void ( __cdecl *Tolk_Unload_t )();
typedef void ( __cdecl *Tolk_TrySAPI_t )( bool );
typedef const wchar_t *( __cdecl *Tolk_DetectScreenReader_t )();
typedef bool ( __cdecl *Tolk_Output_t )( const wchar_t *, bool );
typedef bool ( __cdecl *Tolk_IsSpeaking_t )();
typedef bool ( __cdecl *Tolk_Silence_t )();

static HMODULE s_hTolk = NULL;
static Tolk_Load_t s_Tolk_Load = NULL;
static Tolk_IsLoaded_t s_Tolk_IsLoaded = NULL;
static Tolk_Unload_t s_Tolk_Unload = NULL;
static Tolk_TrySAPI_t s_Tolk_TrySAPI = NULL;
static Tolk_DetectScreenReader_t s_Tolk_Detect = NULL;
static Tolk_Output_t s_Tolk_Output = NULL;
static Tolk_IsSpeaking_t s_Tolk_IsSpeaking = NULL;
static Tolk_Silence_t s_Tolk_Silence = NULL;

static bool s_bAvailable = false;
static std::string s_readerName;
static AccessModSpeechQueue::Queue s_queue;
static std::vector<std::string> s_history;
static int s_historyPos = -1; // -1 = nincs történet-navigációban
static std::string s_lastSpoken;

static std::wstring Utf8ToWide( const std::string &s )
{
	if ( s.empty() )
		return std::wstring();
	int n = MultiByteToWideChar( CP_UTF8, 0, s.c_str(), -1, NULL, 0 );
	if ( n <= 0 )
		return std::wstring();
	std::wstring w( (size_t)( n - 1 ), L'\0' );
	MultiByteToWideChar( CP_UTF8, 0, s.c_str(), -1, &w[0], n );
	return w;
}

static std::string WideToUtf8( const wchar_t *w )
{
	if ( !w || !*w )
		return std::string();
	int n = WideCharToMultiByte( CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL );
	if ( n <= 0 )
		return std::string();
	std::string s( (size_t)( n - 1 ), '\0' );
	WideCharToMultiByte( CP_UTF8, 0, w, -1, &s[0], n, NULL, NULL );
	return s;
}

static bool OutputNow( const std::string &utf8, bool interrupt )
{
	if ( !s_bAvailable || !s_Tolk_Output )
		return false;
	std::wstring w = Utf8ToWide( utf8 );
	bool ok = s_Tolk_Output( w.c_str(), interrupt );
	AccessModLog::Write( "Beszed (%s): %s", ok ? "ok" : "HIBA", utf8.c_str() );
	if ( ok )
		s_lastSpoken = utf8;
	return ok;
}

bool AccessModSpeech::Init( const char *pGameDir )
{
#ifdef _WIN32
	std::string binDir = pGameDir ? pGameDir : ".";
	if ( !binDir.empty() && binDir[binDir.size() - 1] != '\\' && binDir[binDir.size() - 1] != '/' )
		binDir += "\\";
	binDir += "bin\\";
	std::string tolkPath = binDir + "Tolk.dll";

	// A Tolk a saját kliens DLL-jeit (nvdaControllerClient32.dll stb.)
	// név alapján keresi: a bin mappát felvesszük a DLL-keresési útba.
	SetDllDirectoryA( binDir.c_str() );
	s_hTolk = LoadLibraryExA( tolkPath.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH );
	if ( !s_hTolk )
	{
		AccessModLog::Write( "Tolk.dll betoltese sikertelen: %s (hiba: %lu)", tolkPath.c_str(), GetLastError() );
		Msg( "[AccessMod] Tolk.dll nem toltheto be: %s\n", tolkPath.c_str() );
		return false;
	}

	s_Tolk_Load = (Tolk_Load_t)(void *)GetProcAddress( s_hTolk, "Tolk_Load" );
	s_Tolk_IsLoaded = (Tolk_IsLoaded_t)(void *)GetProcAddress( s_hTolk, "Tolk_IsLoaded" );
	s_Tolk_Unload = (Tolk_Unload_t)(void *)GetProcAddress( s_hTolk, "Tolk_Unload" );
	s_Tolk_TrySAPI = (Tolk_TrySAPI_t)(void *)GetProcAddress( s_hTolk, "Tolk_TrySAPI" );
	s_Tolk_Detect = (Tolk_DetectScreenReader_t)(void *)GetProcAddress( s_hTolk, "Tolk_DetectScreenReader" );
	s_Tolk_Output = (Tolk_Output_t)(void *)GetProcAddress( s_hTolk, "Tolk_Output" );
	s_Tolk_IsSpeaking = (Tolk_IsSpeaking_t)(void *)GetProcAddress( s_hTolk, "Tolk_IsSpeaking" );
	s_Tolk_Silence = (Tolk_Silence_t)(void *)GetProcAddress( s_hTolk, "Tolk_Silence" );

	if ( !s_Tolk_Load || !s_Tolk_Output )
	{
		AccessModLog::Write( "Tolk API hianyos (Tolk_Load/Tolk_Output nem talalhato)." );
		return false;
	}

	if ( s_Tolk_TrySAPI )
		s_Tolk_TrySAPI( true ); // SAPI csak tartalék, ha nincs képernyőolvasó
	s_Tolk_Load();
	s_bAvailable = s_Tolk_IsLoaded ? s_Tolk_IsLoaded() : true;

	if ( s_Tolk_Detect )
		s_readerName = WideToUtf8( s_Tolk_Detect() );

	AccessModLog::Write( "Tolk inicializalva. Kepernyoolvaso: %s",
		s_readerName.empty() ? "(nincs, SAPI tartalek)" : s_readerName.c_str() );
	Msg( "[AccessMod] Tolk kesz. Kepernyoolvaso: %s\n",
		s_readerName.empty() ? "nincs (SAPI tartalek)" : s_readerName.c_str() );
	return s_bAvailable;
#else
	(void)pGameDir;
	return false;
#endif
}

void AccessModSpeech::Shutdown()
{
	if ( s_Tolk_Unload )
		s_Tolk_Unload();
	if ( s_hTolk )
		FreeLibrary( s_hTolk );
	s_hTolk = NULL;
	s_bAvailable = false;
	s_queue.Clear();
}

void AccessModSpeech::Speak( const std::string &utf8Text, int priority, bool interrupt )
{
	if ( utf8Text.empty() )
		return;
	s_history.push_back( utf8Text );
	if ( s_history.size() > 50 )
		s_history.erase( s_history.begin() );
	s_historyPos = -1;

	bool speaking = s_Tolk_IsSpeaking && s_Tolk_IsSpeaking();
	if ( interrupt || !speaking )
	{
		if ( priority <= AccessModSpeechQueue::PRIO_STATUS )
		{
			if ( s_queue.HasPending() )
				AccessModLog::Write(
					"Beszed: sorban allo uzenetek eldobva allapot/kritikus uzenet miatt." );
			s_queue.Clear(); // kritikus/állapot üzenet eldobja a háttérsort
		}
		OutputNow( utf8Text, interrupt );
	}
	else
	{
		AccessModLog::Write( "Beszed sorba allitva (prioritas=%d): %s",
			priority, utf8Text.c_str() );
		s_queue.Push( utf8Text, priority );
	}
}

void AccessModSpeech::Update()
{
	if ( !s_bAvailable )
		return;
	if ( s_Tolk_IsSpeaking && s_Tolk_IsSpeaking() )
		return;
	std::string text;
	int prio = 0;
	if ( s_queue.PopNext( text, prio ) )
		OutputNow( text, false );
}

void AccessModSpeech::Stop()
{
	s_queue.Clear();
	if ( s_Tolk_Silence )
		s_Tolk_Silence();
}

void AccessModSpeech::RepeatLast()
{
	if ( !s_lastSpoken.empty() )
		OutputNow( s_lastSpoken, true );
}

void AccessModSpeech::HistoryStep( int direction )
{
	if ( s_history.empty() )
	{
		OutputNow( "Nincs korábbi üzenet.", true );
		return;
	}
	if ( s_historyPos < 0 )
		s_historyPos = (int)s_history.size() - 1;
	else
		s_historyPos += direction;
	if ( s_historyPos < 0 )
		s_historyPos = 0;
	if ( s_historyPos >= (int)s_history.size() )
		s_historyPos = (int)s_history.size() - 1;
	OutputNow( s_history[(size_t)s_historyPos], true );
}

bool AccessModSpeech::IsAvailable() { return s_bAvailable; }
bool AccessModSpeech::IsSpeaking()
{
	return s_Tolk_IsSpeaking && s_Tolk_IsSpeaking();
}
bool AccessModSpeech::HasPending() { return s_queue.HasPending(); }
const char *AccessModSpeech::ScreenReaderName() { return s_readerName.c_str(); }
