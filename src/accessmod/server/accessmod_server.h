#pragma once
class Vector;
void AccessMod_ServerInit();
void AccessMod_ServerLevelInit( const char *pMapName );

// Átvezető jelenet eseménye a kliensnek (AccessModScene user message).
// A sceneentity.cpp hookjai hívják (lásd src/patches): jelenet indulása,
// vége és beszédsor indulása. type: 1 = indulás, 2 = vége, 3 = beszédsor
// (AccessModScene::EventType a shared/scene_monitor.h-ban).
// actorClass/actorName/soundName csak beszédsornál értelmes, egyébként
// üres szöveg. A kliens dönti el a bemondást a jelenetadatbázis alapján.
void AccessMod_SceneEvent( int type, const char *pEntityName,
	const char *pSceneFile, const char *pClassName,
	const char *pActorClass, const char *pActorName,
	const char *pSoundName, bool canceled );

// Célpontjelöltek (ellenséges harci karakterek) küldése a kliensnek
// AccessModTargets user message-ben; az accessmod_target_scan parancs
// hívja, amelyet a kliens célzásparancsai adnak ki.
void AccessMod_SendTargets();

// Szkenner pillanatkép küldése a kliensnek (AccessModScan user message);
// az accessmod_scan_request parancs hívja, amelyet a kliens V/N
// billentyűi adnak ki.
void AccessMod_SendScan();

// Útvonal küldése az odavezetés céljához (AccessModNavPath user
// message); az accessmod_nav_path x y z parancs hívja (G billentyű).
void AccessMod_SendNavPath( const Vector &goal );
