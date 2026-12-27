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
//
// 0.12.1 erosites (a 0.12.0 utani log nelkuli kilepes miatt):
//   - a sor tartalmazza a folyamat azonositojat (pid) is, igy a
//     client/server sorok ugyanahhoz az inditashoz kothetok;
//   - a betolteskor felsoroljuk a bin mappa DLL-keszletet
//     (megvan-e es mekkora): a kevert/hianyos keszlet (pl. zarolt
//     DLL miatt felbemaradt frissites) igy mar a bootstrapbol latszik;
//   - ha a modgyoker nem irhato, tartalekkent a bin mappaba, majd a
//     munkakonyvtarba probalunk irni, hogy valahol maradjon nyom.
// A bootstrap szandekosan nem tolt be mas DLL-t es nem hiv motort:
// csak fajlmuveletek, hogy maga ne lehessen a kilepes oka.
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
#ifdef _WIN32
	// src masolasa dst-be, legfeljebb cap-1 karakter + lezaro nulla.
	// (strncpy az SDK-ban makroval tiltott: use_Q_strncpy_instead.)
	inline void CopyPath( char *dst, size_t cap, const char *src )
	{
		size_t len = strlen( src );
		if ( len > cap - 1 ) len = cap - 1;
		memcpy( dst, src, len );
		dst[len] = '\0';
	}

	inline void AppendPath( char *dst, size_t cap, const char *suffix )
	{
		size_t used = strlen( dst );
		if ( used < cap - 1 )
			strncat( dst, suffix, cap - used - 1 );
	}

	// Egy fajl allapota a bootstrap sorhoz: "nev=megvan(12345)" vagy
	// "nev=HIANYZIK". Csak GetFileAttributesEx, semmi betoltes.
	inline void WriteFileState( FILE *f, const char *dir, const char *name )
	{
		char path[MAX_PATH];
		CopyPath( path, MAX_PATH, dir );
		AppendPath( path, MAX_PATH, name );
		WIN32_FILE_ATTRIBUTE_DATA data;
		if ( GetFileAttributesExA( path, GetFileExInfoStandard, &data ) &&
			!( data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) )
		{
			fprintf( f, " %s=megvan(%lu)", name,
				(unsigned long)data.nFileSizeLow );
		}
		else
			fprintf( f, " %s=HIANYZIK", name );
	}
#endif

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

		// ...\hl2_accessmod\bin\client.dll -> bootstrapBinDir=...\bin\,
		// bootstrapModDir=...\hl2_accessmod\
		char bootstrapBinDir[MAX_PATH];
		char bootstrapModDir[MAX_PATH];
		bootstrapBinDir[0] = '\0';
		bootstrapModDir[0] = '\0';
		if ( modulePath[0] )
		{
			CopyPath( bootstrapBinDir, MAX_PATH, modulePath );
			char *slash = strrchr( bootstrapBinDir, '\\' );
			if ( slash ) *( slash + 1 ) = '\0';
			CopyPath( bootstrapModDir, MAX_PATH, bootstrapBinDir );
			slash = strrchr( bootstrapModDir, '\\' );
			if ( slash ) *slash = '\0';
			slash = strrchr( bootstrapModDir, '\\' );
			if ( slash ) *( slash + 1 ) = '\0';
		}

		char logPath[MAX_PATH];
		FILE *f = NULL;
		if ( bootstrapModDir[0] )
		{
			CopyPath( logPath, MAX_PATH, bootstrapModDir );
			AppendPath( logPath, MAX_PATH, "accessmod_bootstrap.log" );
			f = fopen( logPath, "a" );
		}
		if ( !f && bootstrapBinDir[0] )
		{
			CopyPath( logPath, MAX_PATH, bootstrapBinDir );
			AppendPath( logPath, MAX_PATH, "accessmod_bootstrap.log" );
			f = fopen( logPath, "a" );
		}
		if ( !f )
			f = fopen( "accessmod_bootstrap.log", "a" );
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
		fprintf( f,
			"[%s] Bootstrap: %s betoltodott, verzio=%s, pid=%lu, dll=%s, exe=%s\n",
			stamp, pDllName, pVersion,
			(unsigned long)GetCurrentProcessId(), modulePath, exePath );
		if ( bootstrapBinDir[0] )
		{
			fprintf( f, "[%s] Bootstrap DLL-keszlet (%s):", stamp, pDllName );
			WriteFileState( f, bootstrapBinDir, "client.dll" );
			WriteFileState( f, bootstrapBinDir, "server.dll" );
			WriteFileState( f, bootstrapBinDir, "Tolk.dll" );
			WriteFileState( f, bootstrapBinDir, "nvdaControllerClient32.dll" );
			WriteFileState( f, bootstrapBinDir, "SAAPI32.dll" );
			WriteFileState( f, bootstrapBinDir, "dolapi32.dll" );
			fprintf( f, "\n" );
		}
		if ( bootstrapModDir[0] )
		{
			fprintf( f, "[%s] Bootstrap modfajlok (%s):", stamp, pDllName );
			WriteFileState( f, bootstrapModDir, "gameinfo.txt" );
			WriteFileState( f, bootstrapModDir, "accessmod_version.txt" );
			char cfgDir[MAX_PATH];
			CopyPath( cfgDir, MAX_PATH, bootstrapModDir );
			AppendPath( cfgDir, MAX_PATH, "cfg\\" );
			WriteFileState( f, cfgDir, "accessmod_audio.cfg" );
			WriteFileState( f, cfgDir, "accessmod.cfg" );
			WriteFileState( f, cfgDir, "config.cfg" );
			fprintf( f, "\n" );
		}
		fflush( f );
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
