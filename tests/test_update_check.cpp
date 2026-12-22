// Verziószám és frissítésellenőrzés egységtesztje (motorfüggetlen).
// Futtatás:
//   g++ -std=c++11 -I src/accessmod/shared tests/test_update_check.cpp -o /tmp/test_update_check && /tmp/test_update_check
#include <cassert>
#include <cstdio>
#include <string>
#include "version.h"

using namespace AccessModVersion;

int main()
{
	// Verzióértelmezés és összehasonlítás.
	assert( Compare( "0.6.0", "0.6.0" ) == 0 );
	assert( Compare( "0.7.0", "0.6.0" ) > 0 );
	assert( Compare( "0.6.1", "0.6.0" ) > 0 );
	assert( Compare( "1.0.0", "0.9.9" ) > 0 );
	assert( Compare( "0.5.0", "0.6.0" ) < 0 );
	assert( Compare( "0.6", "0.6.0" ) == 0 );       // hiányzó rész = 0
	assert( Compare( "v0.7.0", "0.6.0" ) > 0 );     // v előtag elfogadott
	assert( Compare( "0.7.0-beta", "0.6.0" ) > 0 ); // utótag nem számít
	assert( Compare( "nem-verzio", "0.6.0" ) == 0 ); // hibás adat: nem jelzünk
	assert( IsNewer( "0.11.0", Current() ) );
	assert( !IsNewer( Current(), Current() ) );

	// Verziófájl értelmezése.
	const char *fileText =
		"# AccessMod legfrissebb verzio\n"
		"version=0.7.0\n"
		"url=https://github.com/pelda/hl2-accessmod/releases/latest\n"
		"notes_hu=Szkenner es odavezetes az elso palyan.\n"
		"ismeretlen_kulcs=barmi\n";
	LatestInfo info = ParseLatestFile( fileText );
	assert( info.valid );
	assert( info.version == "0.7.0" );
	assert( info.url.find( "releases" ) != std::string::npos );
	assert( !info.notesHu.empty() );
	assert( !ParseLatestFile( "" ).valid );
	assert( !ParseLatestFile( "url=https://example.invalid\n" ).valid );
	assert( !ParseLatestFile( "version=abc\n" ).valid );

	// Kikapcsolt ellenőrzés: csend, döntés DISABLED.
	UpdateResult r = DecideUpdate( false, "0.6.0", fileText, "" );
	assert( r.decision == UPDATE_DISABLED );
	assert( r.messageHu.empty() );

	// Nincs adat (internet/fájl nélkül): csendben kihagyjuk.
	r = DecideUpdate( true, "0.6.0", "", "" );
	assert( r.decision == UPDATE_NO_DATA );
	assert( r.messageHu.empty() );

	// Naprakész: nincs értesítés.
	r = DecideUpdate( true, "0.7.0", fileText, "" );
	assert( r.decision == UPDATE_UP_TO_DATE );
	assert( r.messageHu.empty() );
	r = DecideUpdate( true, "0.8.0", fileText, "" );
	assert( r.decision == UPDATE_UP_TO_DATE );

	// Új verzió: értesítés a verziószámokkal és a jóváhagyás említésével.
	r = DecideUpdate( true, "0.6.0", fileText, "" );
	assert( r.decision == UPDATE_AVAILABLE );
	assert( r.latestVersion == "0.7.0" );
	assert( r.messageHu.find( "0.7.0" ) != std::string::npos );
	assert( r.messageHu.find( "0.6.0" ) != std::string::npos );
	assert( r.messageHu.find( "nem történik meg magától" ) != std::string::npos );

	// Ugyanarról a verzióról nem szólunk újra.
	r = DecideUpdate( true, "0.6.0", fileText, "0.7.0" );
	assert( r.decision == UPDATE_AVAILABLE );
	assert( r.messageHu.empty() );

	// Bemondandó verziószöveg tartalmazza az aktuális verziót.
	assert( AnnounceText().find( Current() ) != std::string::npos );

	printf( "test_update_check: OK\n" );
	return 0;
}
