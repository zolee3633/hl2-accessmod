#pragma once
class CUserCmd;
void AccessMod_ClientInit();
void AccessMod_ClientShutdown();
void AccessMod_ClientLevelInit( const char *pMapName );
// CreateMove hook: a navigáció/akciósegítség mozgásállapotát írja a
// CUserCmd-re (gombok, forwardmove/sidemove, nézési irány).
void AccessMod_CreateMove( CUserCmd *cmd );
