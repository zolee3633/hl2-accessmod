// Half-Life 2 AccessMod - legkorabbi indulasi naplo (bootstrap).
// 0.10.3: a felhasznalo torolte a regi logokat, ujrainditott, a jatek
// megis kilepett a menu/verziobemondas elott, es SEMMILYEN uj
// accessmod_client.log nem keletkezett. A kliensnaplo csak a
// CHLClient::PostInit -> AccessMod_ClientInit soran nyilik meg, tehat
// a hiba ez elott van (DLL be sem toltodik, vagy a motor elobb all le).
// Ez a bootstrap statikus inicializalokent, a DLL betoltesekor fut,
// meg CreateInterface/PostInit/Tolk elott, es a sajat DLL utvonalabol
// szamitott modgyokerbe ir accessmod_bootstrap.log fajlt. Ha ez sem
// keletkezik, a client.dll be sem toltodott (rossz mappa/parancsikon,
// hianyzo/zarolt DLL, virusirto, motorhiba). Ha keletkezik, de
// accessmod_client.log nem, a motor a PostInit elott all le.
#pragma once
#include <cstdio>
#include <cstring>
#include <ctime>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#ifdef fopen
#undef fopen
#endif
extern "C" std::FILE *fopen( const char *pPath, const char *pMode );

namespace AccessModBootstrap
{
	inline void WriteLine( const char *pDllName, const char *pVersion )
	{
#ifdef _WIN32
		char modulePath[MAX_PATH];
		modulePath[0] = '\0';
		HMODULE hSelf = NULL;
		if ( GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
				GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				(LPCSTR)&WriteLine, &hSelf ) && hSelf )
			GetModuleFileNameA( hSelf, modulePath, MAX_PATH );
		char logPath[MAX_PATH];
		logPath[0] = '\0';
		if ( modulePath[0] )
		{
			// ...\hl2_accessmod\bin\client.dll -> ...\hl2_accessmod\
			// strncpy az SDK-ban makroval tiltott (use_Q_strncpy_instead).
			size_t len = strlen( modulePath );
			if ( len > MAX_PATH - 1 ) len = MAX_PATH - 1;
			memcpy( logPath, modulePath, len );
			logPath[len] = '\0';
			char *slash = strrchr( logPath, '\\' );
			if ( slash ) *slash = '\0';            // bin mappa
			slash = strrchr( logPath, '\\' );
			if ( slash ) *( slash + 1 ) = '\0';    // modgyoker, zaro perjellel
			strncat( logPath, "accessmod_bootstrap.log",
				MAX_PATH - strlen( logPath ) - 1 );
		}
		else
			memcpy( logPath, "accessmod_bootstrap.log",
				sizeof( "accessmod_bootstrap.log" ) );
		FILE *f = fopen( logPath, "a" );
		if ( !f )
			return;
		time_t now = time( NULL );
		struct tm tmv;
		localtime_s( &tmv, &now );
		char stamp[64];
		strftime( stamp, sizeof( stamp ), "%Y-%m-%d %H:%M:%S", &tmv );
		char exePath[MAX_PATH];
		exePath[0] = '\0';
		GetModuleFileNameA( NULL, exePath, MAX_PATH );
		fprintf( f, "[%s] Bootstrap: %s betoltodott, verzio=%s, dll=%s, exe=%s\n",
			stamp, pDllName, pVersion, modulePath, exePath );
		fclose( f );
#else
		(void)pDllName; (void)pVersion;
#endif
	}

	struct Marker
	{
		Marker( const char *pDllName, const char *pVersion )
		{
			WriteLine( pDllName, pVersion );
		}
	};
}
