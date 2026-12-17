// Átvezető jelenetek (choreographed scene) jelzése és narrációja.
//
// A HL2-ben nincsenek klasszikus, irányítást elvevő cutscene-ek;
// szkriptelt jelenetek vannak, amelyek alatt a játékos többnyire
// mozoghat és nézhet körbe, miközben Alyx és mások beszélnek. A mod
// ezeket külön jelzi: "Jelenet kezdődik: ...", ki beszél és mi történik,
// "Jelenet vége. Új feladat: ...". Jelenet alatt az automatikus
// odavezetés szünetel.
//
// Működés: a szerveroldal a logic_choreographed_scene entitások
// indulását/végét és a beszédsorokat user message-ben küldi a kliensnek
// (lásd accessmod_server.cpp és a sceneentity.cpp hookok a patchben).
// A kliens a jelenetet a kampányonkénti jelenetadatbázishoz illeszti:
//   resource/accessmod/scenes/<hl2|ep1|ep2>/<pályanév>.txt
// Formátum: resource/accessmod/scenes/README.md.
// A döntési logika (szűrés, ismétlésvédelem, odavezetés-szünet) a
// motorfüggetlen shared/scene_monitor.h állapotgépben van.
#pragma once
#include <string>

namespace AccessModSceneGuide
{
	// Pályabetöltéskor: jelenetadatbázis betöltése a pályához.
	void LoadForMap( const char *pGameDir, const char *pMapName );

	// Szerverről érkező jelenetesemény feldolgozása.
	// type: AccessModScene::EVENT_START / EVENT_END / EVENT_SPEAK.
	// actorClass/actorName/soundName csak EVENT_SPEAK esetén értelmes.
	void HandleEvent( int type, const std::string &entityName,
		const std::string &sceneFile, const std::string &className,
		const std::string &actorClass, const std::string &actorName,
		const std::string &soundName, bool canceled );

	// Aktuális vagy legutóbbi jelenetleírás megismétlése (J billentyű).
	void AnnounceRepeat();

	// Tesztbemondás valódi jelenet nélkül (accessmod_scene_test).
	void AnnounceTest();

	// Szüneteljen-e az automatikus odavezetés / lépésváltás.
	bool GuidancePaused();
}
