// Automission állapotgép egységtesztje (0.9.6).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_automission.cpp -o /tmp/test_automission && /tmp/test_automission
#include <cassert>
#include <cstdio>
#include <string>
#include "automission.h"
#include "spoken_menu.h"

using namespace AccessModAutoMission;

static bool Contains( const std::string &t, const char *p )
{
	return t.find( p ) != std::string::npos;
}

int main()
{
	// Alapból kikapcsolva: kézi mód, G nem indít automissiont.
	Controller c;
	assert( !c.Enabled() && !c.Running() );
	assert( c.Start( true, false ) == DECIDE_DISABLED );
	assert( !c.Running() );

	// Bekapcsolás menüben: állapot bemondva, még nem fut.
	std::string msg = c.SetEnabled( true );
	assert( c.Enabled() && !c.Running() );
	assert( Contains( msg, "bekapcsolva" ) );

	// G indítás: lépés indul, megérkezéskor automatikus folytatás.
	assert( c.Start( true, false ) == DECIDE_START_STEP );
	assert( c.Running() && c.WaitingStep() );
	assert( c.StepFinished( true, true, false ) == DECIDE_ADVANCE );
	assert( c.Running() );
	// Utolsó lépés után kész, megáll.
	assert( c.StepFinished( true, false, false ) == DECIDE_STOP_DONE );
	assert( !c.Running() );

	// Jelenet alatt szünet és folytatás, bemondással egyszer.
	assert( c.Start( true, false ) == DECIDE_START_STEP );
	std::string scene;
	assert( c.OnScenePauseChanged( true, scene ) );
	assert( Contains( scene, "szünetel" ) );
	assert( !c.OnScenePauseChanged( true, scene ) );
	assert( c.OnScenePauseChanged( false, scene ) );
	assert( Contains( scene, "folytatom" ) );

	// G újraindítása / kézi beavatkozás leállít.
	msg = c.Stop( "G billentyűvel leállítottad." );
	assert( Contains( msg, "leállítva" ) && Contains( msg, "Kézi mód" ) );
	assert( !c.Running() );

	// Harcban nem indul, és lépés után is átadja az irányítást.
	assert( c.Start( true, true ) == DECIDE_HANDOVER_COMBAT );
	assert( !c.Running() );
	assert( c.Start( true, false ) == DECIDE_START_STEP );
	assert( c.StepFinished( true, true, true ) == DECIDE_HANDOVER_COMBAT );
	assert( !c.Running() );

	// Sikertelen lépés: megáll, nem lép tovább vakon.
	assert( c.Start( true, false ) == DECIDE_START_STEP );
	c.MarkFailed();
	assert( c.StepFinished( true, true, false ) == DECIDE_STOP_FAILED );
	assert( !c.Running() );

	// Nincs küldetésútmutató: pontos megállás.
	assert( c.Start( false, false ) == DECIDE_STOP_NO_STEP );

	// Térképváltás: fut tovább, lépés újraindul.
	assert( c.Start( true, false ) == DECIDE_START_STEP );
	c.OnMapChange();
	assert( c.Running() && c.WaitingStep() );

	// Kikapcsolás futás közben leállít.
	msg = c.SetEnabled( false );
	assert( !c.Enabled() && !c.Running() );
	assert( Contains( msg, "kikapcsolva" ) );

	// Menü: automission kapcsoló a beállításokban, állapotcímkével.
	AccessModMenu::Menu menu;
	menu.Open();
	menu.Move( 2 ); // Beállítások
	menu.Select();
	assert( menu.ItemCount() == 8 );
	menu.Move( 4 ); // Automission mód
	assert( Contains( menu.ItemLabel( 4 ), "Automission mód: kikapcsolva" ) );
	AccessModMenu::Action a = menu.Select();
	assert( a.type == AccessModMenu::ACTION_SETTING );
	assert( a.setting == "automission" );
	menu.SetAutoMission( true );
	assert( Contains( menu.ItemLabel( 4 ), "bekapcsolva" ) );

	printf( "test_automission: OK\n" );
	return 0;
}
