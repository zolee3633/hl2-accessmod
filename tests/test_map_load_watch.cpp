// A pályabetöltés-figyelés egységtesztje (motorfüggetlen logika).
#include "map_load_watch.h"

#include <cassert>
#include <cstdio>

using namespace AccessModMapWatch;

int main()
{
	// Siker: a várt pálya betöltődik, nincs hiba.
	{
		Watch w;
		w.Start( "d1_trainstation_01", "Half-Life 2" );
		assert( w.IsPending() );
		assert( w.Update( 1.0f, false ) == RESULT_NONE );
		assert( w.LevelLoaded( "d1_trainstation_01" ) );
		assert( !w.IsPending() );
		assert( w.Update( 30.0f, true ) == RESULT_NONE );
	}

	// Hibajelzés a türelmi idő előtt nem számít (előző betöltés
	// maradványa lehet), utána viszont igen.
	{
		Watch w;
		w.Start( "d1_trainstation_01", "Half-Life 2" );
		assert( w.Update( 1.0f, true ) == RESULT_NONE );
		assert( w.Update( 1.0f, true ) == RESULT_NONE );
		assert( w.Update( 1.5f, true ) == RESULT_FAILED );
		assert( !w.IsPending() );
	}

	// Időtúllépés: sem siker, sem hibajelzés.
	{
		Watch w;
		w.Start( "ep2_outland_01", "Half-Life 2: Episode Two" );
		Result r = RESULT_NONE;
		for ( int i = 0; i < 30 && r == RESULT_NONE; ++i )
			r = w.Update( 1.0f, false );
		assert( r == RESULT_TIMEOUT );
		assert( !w.IsPending() );
	}

	// Háttérpálya és idegen pálya nem zárja le a figyelést;
	// folytatásnál (üres pályanév) bármelyik valódi pálya igen.
	{
		Watch w;
		w.Start( "d1_trainstation_01", "Half-Life 2" );
		assert( !w.LevelLoaded( "background01" ) );
		assert( !w.LevelLoaded( "ep1_citadel_00" ) );
		assert( w.IsPending() );
		w.Start( "", "Folytatás" );
		assert( !w.LevelLoaded( "background03" ) );
		assert( w.LevelLoaded( "d2_coast_01" ) );
	}

	std::printf( "test_map_load_watch: OK\n" );
	return 0;
}
