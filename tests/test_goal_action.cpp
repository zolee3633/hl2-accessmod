// Célfeloldás és akciósegítség egységtesztje (0.9.1).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_goal_action.cpp -o /tmp/test_goal_action && /tmp/test_goal_action
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "goal_resolution.h"
#include "action_assist.h"

static bool Contains( const std::string &t, const char *p )
{
	return t.find( p ) != std::string::npos;
}

static AccessModGoal::Candidate Cand( const char *cls, const char *name,
	float dist, float bearing, const char *model = "", int health = 100 )
{
	AccessModGoal::Candidate c;
	c.className = cls;
	c.entityName = name;
	c.modelName = model;
	c.distanceMeters = dist;
	c.bearingDeg = bearing;
	c.health = health;
	c.pos[0] = dist * 39.37f;
	return c;
}

int main()
{
	// Joker-egyezés kis/nagybetűtől függetlenül.
	assert( AccessModGoal::WildcardMatch( "*alyx*", "NPC_Alyx_01" ) );
	assert( AccessModGoal::WildcardMatch( "train_door_?", "train_door_3" ) );
	assert( !AccessModGoal::WildcardMatch( "*barney*", "alyx" ) );

	// d1_trainstation_01: vonatról leszállás - előttünk lévő utas
	// nyer a mögöttünk lévő közelebbi utassal szemben.
	{
		std::vector<AccessModGoal::Candidate> all;
		all.push_back( Cand( "npc_citizen", "citizen_behind", 2, 170 ) );
		all.push_back( Cand( "npc_citizen", "citizen_ahead", 8, 10 ) );
		all.push_back( Cand( "prop_door_rotating", "old_door", 3, 180 ) );
		AccessModGoal::Query q;
		q.targetClass = "npc_citizen"; q.targetName = "-";
		q.action = "goto"; q.stepId = "trainstation01_szallj_le";
		AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.entityName == "citizen_ahead" );
		assert( Contains( r.reasonHu, "típusa" ) );
		assert( !r.nearest.empty() );
	}

	// Név-minta és alias (ladder, crate modell alapján).
	{
		std::vector<AccessModGoal::Candidate> all;
		all.push_back( Cand( "func_useableladder", "storage_ladder", 12, 0 ) );
		all.push_back( Cand( "prop_physics", "crate1", 5, 20,
			"models/props_junk/wood_crate001a.mdl" ) );
		all.push_back( Cand( "prop_physics", "barrel1", 3, 0,
			"models/props_c17/oildrum001.mdl" ) );
		AccessModGoal::Query q;
		q.targetClass = "ladder"; q.targetName = "*ladder*";
		q.action = "puzzle"; q.stepId = "trainstation01_raktar_ablak";
		AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.className == "func_useableladder" );
		q.targetClass = "crate"; q.targetName = "-";
		r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.entityName == "crate1" );
	}

	// Tartalék: kijárat előrefelé, nem a mögöttes ajtó; távoli cél is
	// megtalálható (nincs távolságkorlát).
	{
		std::vector<AccessModGoal::Candidate> all;
		all.push_back( Cand( "prop_door_rotating", "behind", 2, 180 ) );
		all.push_back( Cand( "trigger_changelevel", "exit", 150, 5 ) );
		AccessModGoal::Query q;
		q.targetClass = "-"; q.targetName = "-"; q.action = "goto";
		AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.className == "trigger_changelevel" );
		assert( Contains( AccessModGoal::DescribeHu( r.best ),
			"kijárata" ) );
	}

	// Halott NPC és kézben lévő tárgy nem cél; üres pálya: indoklás.
	{
		std::vector<AccessModGoal::Candidate> all;
		all.push_back( Cand( "npc_citizen", "citizen", 5, 0, "", 0 ) );
		AccessModGoal::Candidate held =
			Cand( "weapon_physcannon", "gun", 1, 0 );
		held.owned = true;
		all.push_back( held );
		AccessModGoal::Query q;
		q.targetClass = "npc_citizen"; q.action = "follow";
		AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
		assert( !r.found );
		assert( Contains( r.reasonHu, "nem találtam" ) );
	}

	// Szkriptelt akciósor: raktár/ablak létra->láda->ugrás->leugrás.
	{
		AccessModAction::Sequence seq = AccessModAction::Build(
			"trainstation01_raktar_ablak", "puzzle", "ladder", "-",
			"Ki az ablakon a raktárból" );
		assert( seq.scripted );
		assert( seq.phases.size() >= 10 );
		assert( seq.phases[0].kind == AccessModAction::PHASE_NAV );
		bool hasJump = false, hasDown = false, hasGrab = false;
		for ( size_t i = 0; i < seq.phases.size(); ++i )
		{
			hasJump |= seq.phases[i].kind ==
				AccessModAction::PHASE_JUMP_FORWARD;
			hasDown |= seq.phases[i].kind ==
				AccessModAction::PHASE_JUMP_DOWN;
			hasGrab |= seq.phases[i].kind ==
				AccessModAction::PHASE_GRAB;
		}
		assert( hasJump && hasDown && hasGrab );

		AccessModAction::Runner runner;
		std::string msg = runner.Start( seq, 0.0 );
		assert( Contains( msg, "Akciósegítség indul" ) );
		assert( runner.WaitingNav() );
		msg = runner.NavArrived( 5.0 );
		assert( Contains( msg, "rész-lépés" ) );
		// Időzített mászás fázis lejár.
		msg = runner.Update( 9.0 );
		assert( Contains( msg, "ládához" ) );
		// B újranyomása ugrik.
		msg = runner.Skip( 10.0 );
		assert( Contains( msg, "megfogása" ) );
		assert( Contains( runner.Stop(), "leállítva" ) );
	}

	// Általános sor use lépéshez és sikátor szkript.
	{
		AccessModAction::Sequence seq = AccessModAction::Build(
			"ismeretlen", "use", "func_button", "-", "Kapcsoló" );
		assert( !seq.scripted && seq.phases.size() == 2 );
		seq = AccessModAction::Build( "trainstation02_sikátor",
			"puzzle", "-", "-", "Sikátor" );
		assert( seq.scripted );
	}

	// Kiválasztott szkennerobjektum akciósora (0.9.4): embernél
	// követés, tárgynál felvétel, ajtónál használat.
	{
		AccessModScan::Object alyx;
		alyx.className = "npc_alyx"; alyx.health = 100;
		AccessModAction::Sequence seq =
			AccessModAction::SelectedSequence( alyx );
		assert( seq.phases.size() == 2 );
		assert( seq.phases[0].kind == AccessModAction::PHASE_NAV );
		assert( seq.phases[0].targetClass == "npc_alyx" );
		assert( Contains( seq.phases[0].announceHu, "követem" ) );
		assert( Contains( seq.phases[1].announceHu, "Előtte vagy: Alyx" ) );

		AccessModScan::Object kit;
		kit.className = "item_healthkit";
		seq = AccessModAction::SelectedSequence( kit );
		assert( seq.phases[1].kind == AccessModAction::PHASE_USE );
		assert( Contains( seq.phases[1].announceHu, "Felvétel" ) );

		AccessModScan::Object door;
		door.className = "prop_door_rotating";
		seq = AccessModAction::SelectedSequence( door );
		assert( seq.phases[1].kind == AccessModAction::PHASE_USE );

		// Follow lépés általános sora követést mond.
		seq = AccessModAction::Build( "ep1_kovesd_alyxot", "follow",
			"npc_alyx", "-", "Kövesd Alyxot" );
		assert( seq.phases.size() == 2 );
		assert( Contains( seq.phases[1].announceHu, "Tovább követem" ) );
	}

	// Üdítőautomata célfeloldás és akciósor (0.9.6): modell alapján,
	// prop_physics és ajtóváltozat közül a közelebbi nyer.
	{
		std::vector<AccessModGoal::Candidate> all;
		all.push_back( Cand( "prop_physics", "vending1", 9, 0,
			"models/props_c17/vendingmachinesoda01a.mdl" ) );
		all.push_back( Cand( "func_door", "secret_door", 6, 10,
			"models/props_c17/vendingmachinesoda01a_door.mdl" ) );
		all.push_back( Cand( "prop_physics", "crate1", 2, 0,
			"models/props_junk/wood_crate001a.mdl" ) );
		AccessModGoal::Query q;
		q.targetClass = "vending_machine"; q.targetName = "-";
		q.action = "use"; q.stepId = "trainstation05_uditoautomata";
		AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.entityName == "secret_door" );
		assert( Contains( AccessModGoal::DescribeHu( r.best ),
			"üdítőautomata" ) );

		AccessModAction::Sequence seq = AccessModAction::Build(
			"trainstation05_uditoautomata", "use", "vending_machine",
			"-", "Az üdítőautomata titkos ajtaja" );
		assert( seq.scripted && seq.phases.size() == 5 );
		assert( seq.phases[0].kind == AccessModAction::PHASE_NAV );
		assert( seq.phases[0].targetClass == "vending_machine" );
		assert( seq.phases[1].kind == AccessModAction::PHASE_USE );
		assert( Contains( seq.phases[0].announceHu, "üdítőautomatához" ) );

		// Kiválasztott üdítőautomata B-sora: odavezetés + használat.
		AccessModScan::Object vending;
		vending.className = "prop_physics";
		vending.modelName = "models/props_c17/vendingmachinesoda01a.mdl";
		seq = AccessModAction::SelectedSequence( vending );
		assert( seq.phases.size() == 2 );
		assert( seq.phases[1].kind == AccessModAction::PHASE_USE );
		assert( Contains( seq.titleHu, "üdítőautomata" ) );
	}
	// Alyx követése (0.9.7, naplóhiba): szkriptelt állapotban
	// Alyx életereje 0 lehet; pontos osztályegyezésnek kell
	// nyernie a közelebbi Kleinerrel szemben.
	{
		std::vector<AccessModGoal::Candidate> all;
		AccessModGoal::Candidate alyx = Cand( "npc_alyx", "alyx", 20, 0 );
		alyx.health = 0;
		all.push_back( alyx );
		all.push_back( Cand( "npc_kleiner", "kleiner", 3, 0 ) );
		AccessModGoal::Query q;
		q.targetClass = "npc_alyx"; q.targetName = "-";
		q.action = "follow"; q.stepId = "trainstation05_kovess_alyxot";
		AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.className == "npc_alyx" );
		assert( r.tier == 2 );
		// Ha Alyx egyáltalán nincs, a tartalék bemondva Kleiner.
		all.erase( all.begin() );
		r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.className == "npc_kleiner" );
		assert( Contains( r.reasonHu, "nem található" ) );
	}
	// Vasútállomás-kijutás rögzített célokkal (0.9.9): nem mozgó
	// utas-entitást követünk, a célkoordináta a naplókból való.
	{
		AccessModAction::Sequence seq = AccessModAction::Build(
			"trainstation01_szallj_le", "goto", "npc_citizen", "-",
			"Szállj le a vonatról" );
		assert( seq.scripted && seq.phases.size() == 2 );
		assert( seq.phases[0].kind == AccessModAction::PHASE_NAV );
		assert( seq.phases[0].hasTargetPos );
		assert( seq.phases[0].targetPos[0] == -4886.0f );
		assert( Contains( seq.phases[0].announceHu, "peronra" ) );
		seq = AccessModAction::Build( "trainstation01_csarnok",
			"goto", "npc_citizen", "-", "Csarnok" );
		assert( seq.scripted && seq.phases[0].hasTargetPos );
		assert( seq.phases[0].targetPos[0] == -3960.0f );
		seq = AccessModAction::Build( "trainstation01_ellenorzes",
			"goto", "npc_citizen", "-", "Ellenőrzés" );
		assert( seq.scripted && seq.phases[0].hasTargetPos );
		assert( seq.phases[0].targetPos[0] == -3994.0f );
	}
	// Kihallgatószoba: nem egyenesen Barneyra, hanem ellenőrzés
	// -> várakozás a rendőrre -> Barney. Sikertelen odavezetés
	// jelölődik, automission nem lép tovább sikerként.
	{
		AccessModAction::Sequence seq = AccessModAction::Build(
			"trainstation01_kihallgatas", "follow", "npc_barney", "-",
			"A kihallgatószoba" );
		assert( seq.scripted && seq.phases.size() == 4 );
		assert( seq.phases[0].hasTargetPos );
		assert( seq.phases[1].kind == AccessModAction::PHASE_WAIT );
		assert( seq.phases[2].targetClass == "npc_barney" );
		AccessModAction::Runner runner;
		runner.Start( seq, 0.0 );
		assert( !runner.Failed() );
		// 0.10.0: első hiba = újrapróbálás ugyanarra a fázisra,
		// még nem sikertelen; második hiba = sikertelen sor.
		std::string retry = runner.NavFailed( 5.0 );
		assert( Contains( retry, "újrapróbálom" ) );
		assert( !runner.Failed() );
		assert( runner.Index() == 0 );
		assert( runner.WaitingNav() );
		runner.NavFailed( 10.0 );
		assert( runner.Failed() );
	}

	// 0.10.0: minden vasútállomás-lépésnek szkriptelt sora van
	// (kivéve a G-Man intrót és a működő tetőt, amit nem
	// piszkálunk), bemondó fázis tájékozódási szünetet tart.
	{
		const char *steps[] = {
			"trainstation02_ter", "trainstation02_jatszoter",
			"trainstation03_lepcso", "trainstation03_emelet",
			"trainstation03_menekules", "trainstation04_alyx",
			"trainstation05_kovess_alyxot",
			"trainstation05_teleport", "trainstation05_hev",
			"trainstation05_teleport_elokeszites",
			"trainstation01_raktar_ablak",
			"trainstation05_uditoautomata" };
		for ( size_t i = 0; i < sizeof( steps ) / sizeof( steps[0] ); ++i )
		{
			AccessModAction::Sequence seq = AccessModAction::Build(
				steps[i], "goto", "-", "-", "Teszt" );
			assert( seq.scripted );
			assert( seq.phases.size() >= 2 );
			for ( size_t j = 0; j < seq.phases.size(); ++j )
			{
				assert( !seq.phases[j].announceHu.empty() );
				if ( seq.phases[j].kind ==
					AccessModAction::PHASE_ANNOUNCE )
					assert( seq.phases[j].duration >= 1.0 );
			}
		}
		// Teleport: Kleinerhez vezet, nem wait-csend.
		AccessModAction::Sequence tp = AccessModAction::Build(
			"trainstation05_teleport", "goto", "npc_kleiner", "-",
			"A teleport" );
		assert( tp.phases[0].targetClass == "npc_kleiner" );
		// HEV: nem E-felvétel, hanem besétálás a fülkébe.
		AccessModAction::Sequence hev = AccessModAction::Build(
			"trainstation05_hev", "use", "item_suit", "-", "HEV" );
		bool hasClimb = false;
		for ( size_t j = 0; j < hev.phases.size(); ++j )
			if ( hev.phases[j].kind == AccessModAction::PHASE_CLIMB )
				hasClimb = true;
		assert( hasClimb );
		// Runner: bemondó fázis kivárja az idejét.
		AccessModAction::Runner r;
		AccessModAction::Sequence one;
		one.titleHu = "Teszt";
		one.phases.push_back( AccessModAction::Phase(
			AccessModAction::PHASE_ANNOUNCE, "Szünet." ) );
		one.phases.push_back( AccessModAction::Phase(
			AccessModAction::PHASE_ANNOUNCE, "Második." ) );
		r.Start( one, 0.0 );
		assert( r.Update( 0.5 ).empty() );
		assert( !r.Update( 2.0 ).empty() );
	}


	// Episode One sprint (0.11.0): nyitójelenet vezetés nélkül,
	// Dog/gravitációs fegyver, deszkák, furgon, első Zombine.
	{
		AccessModAction::Sequence seq = AccessModAction::Build(
			"ep1_00_ebredes", "wait", "npc_alyx", "-", "Ébredés" );
		assert( seq.scripted && seq.phases.size() >= 3 );
		assert( Contains( seq.phases[0].announceHu, "Nincs vezetés" ) );
		seq = AccessModAction::Build( "ep1_00_gravgun", "use",
			"npc_dog", "-", "Gravitációs fegyver" );
		assert( seq.scripted && seq.phases[0].targetClass == "npc_dog" );
		seq = AccessModAction::Build( "ep1_00_deszkak", "puzzle",
			"movable", "-", "Deszkák" );
		bool hasPull = false;
		for ( size_t i = 0; i < seq.phases.size(); ++i )
			hasPull |= seq.phases[i].kind == AccessModAction::PHASE_PULL;
		assert( seq.scripted && hasPull );
		seq = AccessModAction::Build( "ep1_c17_vonat_zombine", "combat",
			"npc_zombine", "-", "Zombine" );
		bool hasBack = false, hasFlash = false;
		for ( size_t i = 0; i < seq.phases.size(); ++i )
		{
			hasBack |= seq.phases[i].kind == AccessModAction::PHASE_BACK;
			hasFlash |= seq.phases[i].kind == AccessModAction::PHASE_FLASHLIGHT;
		}
		assert( seq.scripted && hasBack && hasFlash );
		// Energia-gömb alias és töltőállomás alias.
		std::vector<AccessModGoal::Candidate> all;
		all.push_back( Cand( "prop_combine_ball", "orb", 5, 0 ) );
		all.push_back( Cand( "item_healthcharger", "charger", 3, 0 ) );
		AccessModGoal::Query q;
		q.targetClass = "energy_orb"; q.action = "puzzle";
		AccessModGoal::Result r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.className == "prop_combine_ball" );
		q.targetClass = "charger"; q.action = "use";
		r = AccessModGoal::Resolve( all, q );
		assert( r.found && r.best.className == "item_healthcharger" );
	}
	printf( "test_goal_action: OK\n" );
	return 0;
}
