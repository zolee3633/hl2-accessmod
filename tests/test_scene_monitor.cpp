// A jelenetjelzés állapotgépének egységtesztje (motorfüggetlen).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_scene_monitor.cpp -o /tmp/test_scene_monitor && /tmp/test_scene_monitor
#include "scene_monitor.h"
#include <cassert>
#include <cstdio>

using namespace AccessModScene;

int main()
{
	// Háttérjelenet-szűrés: instanced és idle/background soha nem jelzendő.
	assert( IsBackgroundScene( "instanced_scripted_scene", "", "scenes/alyx/talk.vcd" ) );
	assert( IsBackgroundScene( "logic_choreographed_scene", "scene_idle", "scenes/x.vcd" ) );
	assert( IsBackgroundScene( "logic_choreographed_scene", "", "scenes/background/citizen.vcd" ) );
	assert( !IsBackgroundScene( "logic_choreographed_scene", "gman_intro", "scenes/trainyard/gman.vcd" ) );

	Monitor m;
	std::string key = MakeKey( "gman_intro", "scenes/trainyard/gman.vcd" );

	// Ismert, fontos jelenet: bemondás + odavezetés szünetel.
	Decision d = m.OnStart( key, true, true, false, 10.0 );
	assert( d.announce );
	assert( d.guidancePaused );
	assert( m.MajorSceneActive() );
	assert( m.GuidancePaused() );

	// Beszélő: első váltás bemondandó, ismétlés és gyors váltás nem.
	assert( m.OnSpeak( key, "npc_gman|gman", 11.0 ) );
	assert( !m.OnSpeak( key, "npc_gman|gman", 14.0 ) );
	assert( !m.OnSpeak( key, "npc_alyx|alyx", 11.5 ) ); // ritkítás
	assert( m.OnSpeak( key, "npc_alyx|alyx", 14.0 ) );

	// Ugyanaz a jelenet újraindítva aktív állapotban: nincs új bemondás.
	d = m.OnStart( key, true, true, false, 15.0 );
	assert( !d.announce );

	// Vége: bemondandó, odavezetés újra él.
	d = m.OnEnd( key, false, 40.0 );
	assert( d.announce );
	assert( !d.guidancePaused );
	assert( !m.IsActive() );

	// Hurkolódó újraindulás 3 másodpercen belül: nincs bemondás,
	// de fontos jelenetként az odavezetés szünetel alatta.
	d = m.OnStart( key, true, true, false, 41.0 );
	assert( !d.announce );
	assert( d.guidancePaused );
	d = m.OnEnd( key, false, 70.0 );
	assert( !d.announce ); // kezdete sem mondódott be

	// Ismeretlen jelenet alapmódban: nincs bemondás, nincs szünet.
	std::string unknown = MakeKey( "scene_x", "scenes/unknown.vcd" );
	d = m.OnStart( unknown, false, true, false, 100.0 );
	assert( !d.announce );
	assert( !d.guidancePaused );
	assert( !m.OnSpeak( unknown, "npc_alyx|alyx", 101.0 ) );
	d = m.OnEnd( unknown, false, 110.0 );
	assert( !d.announce );

	// Annotációs módban (2) az ismeretlen jelenet is bemondódik.
	m.Configure( ANNOUNCE_ALL, true );
	d = m.OnStart( unknown, false, true, false, 120.0 );
	assert( d.announce );
	d = m.OnEnd( unknown, true, 130.0 );
	assert( d.announce );

	// Kikapcsolt módban (0) semmi nem mondódik be.
	m.Configure( ANNOUNCE_OFF, true );
	d = m.OnStart( key, true, true, false, 200.0 );
	assert( !d.announce );
	m.OnEnd( key, false, 210.0 );

	// Háttérjelenet annotációs módban sem jelzendő.
	m.Configure( ANNOUNCE_ALL, true );
	d = m.OnStart( MakeKey( "", "scenes/idle.vcd" ), false, true, true, 220.0 );
	assert( !d.announce );
	assert( !m.IsActive() );

	// Odavezetés-szünet kikapcsolva: bemondás van, szünet nincs.
	m.Configure( ANNOUNCE_KNOWN, false );
	d = m.OnStart( key, true, true, false, 300.0 );
	assert( d.announce );
	assert( !d.guidancePaused );
	assert( !m.GuidancePaused() );
	m.OnEnd( key, false, 330.0 );

	// Nem fontos (major=0) ismert jelenet alapmódban nem mondódik be.
	m.Configure( ANNOUNCE_KNOWN, true );
	d = m.OnStart( MakeKey( "breen_bg", "scenes/breen.vcd" ), true, false, false, 400.0 );
	assert( !d.announce );
	assert( !d.guidancePaused );

	// Kis jelenet (nag/loop, 0.9.7): leírás és szünet nincs, de a
	// beszélő bemondódik.
	m.Configure( ANNOUNCE_KNOWN, true );
	assert( IsMinorScene( "plug_nag_loopall_lcs",
		"scenes/k_lab/loopall_plugnag.vcd" ) );
	assert( !IsMinorScene( "lab01_lcs", "scenes/k_lab/lab01.vcd" ) );
	std::string nag = MakeKey( "plug_nag_loopall_lcs",
		"scenes/k_lab/loopall_plugnag.vcd" );
	d = m.OnStart( nag, true, true, false, 500.0, false, true );
	assert( !d.announce );
	assert( !m.GuidancePaused() );
	assert( m.OnSpeak( nag, "npc_alyx|alyx", 501.0 ) );
	m.OnEnd( nag, false, 510.0 );

	// Dedup: már bemondott jelenet következő szegmense nem mondja
	// újra a leírást, de szüneteltet és beszélőt követ.
	std::string seg = MakeKey( "teleport_01a_scene",
		"scenes/k_lab/teleport01a.vcd" );
	d = m.OnStart( seg, true, true, false, 520.0, true, false );
	assert( !d.announce );
	assert( m.GuidancePaused() );
	assert( m.OnSpeak( seg, "npc_kleiner|kleiner", 521.0 ) );
	// Szünet-időkorlát: 90 mp után feloldódik, ha a vég elmarad.
	m.Tick( 520.0 + 91.0 );
	assert( !m.GuidancePaused() );
	m.OnEnd( seg, false, 620.0 );

	printf( "test_scene_monitor: OK\n" );
	return 0;
}
