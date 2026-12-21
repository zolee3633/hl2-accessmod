// Küldetésútmutató: pályánkénti lépésadatbázis magyar instrukciókkal.
// Formátum: resource/accessmod/missions/<hl2|ep1|ep2>/<pályanév>.txt (KeyValues-szerű, lásd
// a mod mappában lévő ep1_citadel_00.txt mintát és a README-t).
#pragma once
#include <string>
#include <vector>

struct AccessModMissionStep
{
	std::string id;
	std::string title;        // rövid cím, pl. "Kövesd Alyxot"
	std::string instruction;  // mi a feladat, merre kell haladni
	std::string hint1;        // általános cél
	std::string hint2;        // konkrét irány / művelet
	std::string hint3;        // lépésről lépésre
	std::string action;       // follow / goto / use / wait / combat / puzzle
	std::string targetClass;  // pl. npc_alyx (odavezetési cél, későbbi mérföldkő)
	std::string targetName;   // entitásnév, ha van
	float targetPos[3];       // célkoordináta (0,0,0 = nincs)
	bool hasTargetPos;
	float radius;             // lépés teljesül, ha a játékos ennyire közel ér (egység)
	bool combat;              // harc következik ebben a lépésben
	AccessModMissionStep() : hasTargetPos( false ), radius( 128.0f ), combat( false )
	{
		targetPos[0] = targetPos[1] = targetPos[2] = 0.0f;
	}
};

namespace AccessModMission
{
	void LoadForMap( const char *pGameDir, const char *pMapName );
	void Update(); // közelség alapján automatikus lépésváltás
	bool HasSteps();
	const AccessModMissionStep *CurrentStep();
	const AccessModMissionStep *NextStepPeek(); // következő lépés váltás nélkül (automission)
	bool HasNextStep();
	void AnnounceCurrent( bool withInstruction );
	void AnnounceHint();          // fokozatos hint: minden hívás részletesebb
	void NextStep( bool manual );
	void PrevStep();
}
