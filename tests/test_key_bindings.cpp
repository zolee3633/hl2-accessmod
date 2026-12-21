// Billentyűkiosztás-logika és bemondott billentyűmenü egységtesztje
// (motorfüggetlen).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_key_bindings.cpp -o /tmp/test_key_bindings && /tmp/test_key_bindings
#include <cassert>
#include <cstdio>
#include <string>
#include "key_bindings.h"
#include "spoken_menu.h"

using namespace AccessModKeys;

static bool Contains( const std::string &text, const char *part )
{
	return text.find( part ) != std::string::npos;
}

int main()
{
	// Alapértelmezett kiosztás: játék- és modműveletek, duplikátum nélkül.
	Layout layout;
	assert( layout.IsDefault() );
	int fwd = FindAction( "+forward" );
	int jump = FindAction( "+jump" );
	int health = FindAction( "accessmod_health" );
	int menu = FindAction( "accessmod_menu" );
	int quicksave = FindAction( "save quick" );
	assert( fwd >= 0 && jump >= 0 && health >= 0 && menu >= 0 && quicksave >= 0 );
	assert( layout.KeyFor( fwd ) == "W" );
	assert( layout.KeyFor( jump ) == "SPACE" );
	assert( layout.KeyFor( health ) == "H" );
	assert( layout.KeyFor( menu ) == "F2" );
	assert( layout.KeyFor( quicksave ).empty() ); // F6 a modé, lásd fejléc
	for ( int i = 0; i < ActionCount(); ++i )
	{
		std::string key = layout.KeyFor( i );
		if ( !key.empty() )
			assert( layout.ActionForKey( key ) == i ); // nincs duplikált billentyű
	}

	// Normalizálás és magyar billentyűnevek.
	assert( NormalizeKey( "escape" ) == "ESC" );
	assert( NormalizeKey( "\"w\"" ) == "W" );
	assert( KeyNameHu( "SPACE" ) == "szóköz" );
	assert( KeyNameHu( "MOUSE1" ) == "bal egérgomb" );
	assert( KeyNameHu( "MWHEELDOWN" ) == "egérgörgő le" );
	assert( KeyNameHu( "F7" ) == "F7" );
	assert( KeyNameHu( "" ) == "nincs hozzárendelve" );

	// NVDA-ütközés csak az ismert módosítóbillentyűkre jelez.
	assert( !NvdaConflictHu( "INS" ).empty() );
	assert( !NvdaConflictHu( "CAPSLOCK" ).empty() );
	assert( NvdaConflictHu( "F7" ).empty() );
	assert( NvdaConflictHu( "W" ).empty() );

	// Szabad billentyű hozzárendelése bemondással.
	{
		RebindSession s;
		std::string msg = s.Begin( &layout, health );
		assert( Contains( msg, "Életerő bemondása" ) );
		assert( Contains( msg, "H billentyű" ) );
		assert( Contains( msg, "Nyomd meg az új billentyűt" ) );
		msg = s.FeedKey( "p" ); // P szabad (B a kontextus-akcióé, G az odavezetésé)
		assert( s.GetState() == RebindSession::STATE_DONE );
		assert( layout.KeyFor( health ) == "P" );
		assert( Contains( msg, "P billentyű" ) );
	}

	// Escape megszakít, a kiosztás nem változik.
	{
		RebindSession s;
		s.Begin( &layout, health );
		s.FeedKey( "ESCAPE" );
		assert( s.GetState() == RebindSession::STATE_CANCELED );
		assert( layout.KeyFor( health ) == "P" );
	}

	// Ugyanaz a billentyű: nincs változás, de visszajelzés van.
	{
		RebindSession s;
		s.Begin( &layout, health );
		std::string msg = s.FeedKey( "P" );
		assert( s.GetState() == RebindSession::STATE_DONE );
		assert( Contains( msg, "már" ) );
	}

	// Ütközés + csere: a két művelet billentyűt cserél.
	{
		RebindSession s;
		s.Begin( &layout, fwd ); // W
		std::string msg = s.FeedKey( "P" ); // az életerőé
		assert( s.GetState() == RebindSession::STATE_CONFLICT );
		assert( s.OtherAction() == health );
		assert( Contains( msg, "Ütközés" ) );
		assert( Contains( msg, "Életerő bemondása" ) );
		msg = s.ResolveConflict( RebindSession::CHOICE_SWAP );
		assert( s.GetState() == RebindSession::STATE_DONE );
		assert( layout.KeyFor( fwd ) == "P" );
		assert( layout.KeyFor( health ) == "W" );
		assert( Contains( msg, "Csere kész" ) );
	}

	// Ütközés + felülírás: a másik művelet billentyű nélkül marad.
	{
		RebindSession s;
		s.Begin( &layout, fwd ); // G
		s.FeedKey( "W" );        // az életerőé
		assert( s.GetState() == RebindSession::STATE_CONFLICT );
		s.ResolveConflict( RebindSession::CHOICE_OVERWRITE );
		assert( layout.KeyFor( fwd ) == "W" );
		assert( layout.KeyFor( health ).empty() );
	}

	// Ütközés + mégse: semmi nem változik.
	{
		RebindSession s;
		s.Begin( &layout, fwd );
		s.FeedKey( "SPACE" ); // ugrás
		assert( s.GetState() == RebindSession::STATE_CONFLICT );
		s.ResolveConflict( RebindSession::CHOICE_CANCEL );
		assert( s.GetState() == RebindSession::STATE_CANCELED );
		assert( layout.KeyFor( fwd ) == "W" );
		assert( layout.KeyFor( jump ) == "SPACE" );
	}

	// NVDA-figyelmeztetés: előbb döntés kell, csak utána rögzít.
	{
		RebindSession s;
		s.Begin( &layout, health ); // jelenleg nincs billentyűje
		std::string msg = s.FeedKey( "INS" );
		assert( s.GetState() == RebindSession::STATE_NVDA_WARN );
		assert( Contains( msg, "NVDA" ) );
		assert( layout.KeyFor( health ).empty() ); // még nem változott
		s.ConfirmNvda( false );
		assert( s.GetState() == RebindSession::STATE_CANCELED );
		assert( layout.KeyFor( health ).empty() );

		RebindSession s2;
		s2.Begin( &layout, health );
		s2.FeedKey( "INS" );
		s2.ConfirmNvda( true );
		assert( s2.GetState() == RebindSession::STATE_DONE );
		assert( layout.KeyFor( health ) == "INS" );
	}

	// Profil mentése és visszaolvasása (export/import kör).
	{
		std::string cfg = layout.SerializeCfg();
		assert( Contains( cfg, "bind \"W\" \"+forward\"" ) );
		assert( Contains( cfg, "bind \"INS\" \"accessmod_health\"" ) );
		Layout loaded;
		loaded.ResetDefaults();
		int ignored = -1;
		int applied = loaded.ParseCfg( cfg, &ignored );
		assert( applied > 0 );
		assert( ignored == 0 );
		assert( loaded.KeyFor( health ) == "INS" );
		assert( loaded.KeyFor( fwd ) == "W" );
	}

	// Import ismeretlen és ütköző sorokkal: az ismeretlen kimarad,
	// duplikált billentyű nem marad a kiosztásban.
	{
		Layout l;
		int ignored = 0;
		int applied = l.ParseCfg(
			"bind \"p\" \"+jump\"\n"
			"bind \"P\" \"+forward\"\n"          // P már az ugrásé volt
			"bind \"o\" \"valami_ismeretlen\"\n"
			"// megjegyzés\n"
			"accessmod_speech_enabled 1\n", &ignored );
		assert( applied == 2 );
		assert( ignored == 1 );
		assert( l.KeyFor( fwd ) == "P" );
		assert( l.KeyFor( jump ).empty() );
	}

	// Alapértelmezett kiosztás visszaállítása.
	layout.ResetDefaults();
	assert( layout.IsDefault() );
	assert( layout.KeyFor( health ) == "H" );

	// --- Bemondott menü: billentyűbeállítás szint ---
	using namespace AccessModMenu;
	Menu m;
	m.SetKeyLayout( &layout );
	m.Open();
	m.Move( 1 ); // Játékválasztás
	m.Move( 1 ); // Beállítások
	Action a = m.Select();
	assert( a.type == ACTION_NONE );
	assert( m.GetLevel() == LEVEL_SETTINGS );
	// Beállítások: 5 kapcsoló (automission is) + Billentyűbeállítások
	// + Verzió/frissítés + Vissza
	assert( m.ItemCount() == 8 );
	assert( Contains( m.ItemLabel( 4 ), "Automission mód: kikapcsolva" ) );
	for ( int i = 0; i < 5; ++i )
		m.Move( 1 );
	assert( m.ItemLabel( 5 ) == "Billentyűbeállítások" );
	a = m.Select();
	assert( m.GetLevel() == LEVEL_KEYS );
	assert( m.ItemCount() == ActionCount() + 2 );
	assert( Contains( m.AnnounceText(), "Előre mozgás: W billentyű" ) );

	// Művelet kiválasztása rögzítést indít (a kliens rögzít).
	a = m.Select();
	assert( a.type == ACTION_KEY_REBIND );
	assert( a.setting == "+forward" );

	// Ütközés-döntési szint: csere / felülírás / mégse.
	m.OpenKeysConflict();
	assert( m.IsKeysChoiceLevel() );
	assert( m.ItemCount() == 3 );
	a = m.Select();
	assert( a.type == ACTION_KEYS_CONFLICT_CHOICE );
	assert( a.setting == "swap" );
	m.OpenKeysConflict();
	m.Move( 1 );
	m.Move( 1 );
	a = m.Select();
	assert( a.setting == "cancel" );

	// NVDA-figyelmeztetési szint.
	m.OpenKeysNvdaWarn();
	assert( m.ItemCount() == 2 );
	a = m.Select();
	assert( a.type == ACTION_KEYS_NVDA_CHOICE );
	assert( a.setting == "confirm" );

	// Visszaállítás megerősítéssel: alapból a „Mégse" áll.
	m.ReturnToKeys( ActionCount() ); // visszaállítás pontja
	assert( Contains( m.ItemLabel( ActionCount() ),
		"Alapértelmezett kiosztás visszaállítása" ) );
	a = m.Select();
	assert( m.GetLevel() == LEVEL_KEYS_CONFIRM_RESET );
	assert( Contains( m.AnnounceText(), "Mégse" ) );
	a = m.Select(); // Mégse
	assert( a.type == ACTION_NONE );
	assert( m.GetLevel() == LEVEL_KEYS );
	m.Select();     // újra a visszaállítás pontja
	m.Move( -1 );   // Igen
	a = m.Select();
	assert( a.type == ACTION_KEYS_RESET );
	assert( m.GetLevel() == LEVEL_KEYS );

	// Vissza a beállításokba, majd a főmenübe.
	m.ReturnToKeys( ActionCount() + 1 ); // Vissza
	m.Select();
	assert( m.GetLevel() == LEVEL_SETTINGS );
	m.Back();
	assert( m.GetLevel() == LEVEL_MAIN );

	printf( "test_key_bindings: OK\n" );
	return 0;
}
