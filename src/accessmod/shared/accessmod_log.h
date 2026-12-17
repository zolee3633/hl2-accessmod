// Half-Life 2 AccessMod (HL2 + Episode One + Episode Two) - egyszeru naplozas (kliens es szerver).
#pragma once
#include <cstdio>
#include <cstdarg>
#include <ctime>
#include <string>

// A Source SDK kliens/szerver projektjei "fopen=dont_use_fopen"
// makróval tiltják az fopen-t (a stdio.h deklarációja is átneveződik,
// ezért az #undef önmagában nem elég: a valódi fopen-t újra kell
// deklarálni, különben fordítási/linkelési hiba lesz). A napló és a
// kliens profilfájl-kezelése szándékosan stdio-t használ, a mod
// saját mappájába írva.
#ifdef fopen
#undef fopen
#endif
extern "C" std::FILE *fopen( const char *pPath, const char *pMode );

namespace AccessModLog
{
	inline std::string &Path()
	{
		static std::string s_path;
		return s_path;
	}

	inline void Init( const char *pGameDir, const char *pFileName )
	{
		Path() = pGameDir ? pGameDir : ".";
		if ( !Path().empty() && Path()[Path().size() - 1] != '\\' && Path()[Path().size() - 1] != '/' )
			Path() += "\\";
		Path() += pFileName;
		FILE *f = fopen( Path().c_str(), "a" );
		if ( f )
		{
			fprintf( f, "\n==== AccessMod naplo indult ====\n" );
			fclose( f );
		}
	}

	inline void Write( const char *pFormat, ... )
	{
		if ( Path().empty() )
			return;
		char buf[4096];
		va_list args;
		va_start( args, pFormat );
		vsnprintf( buf, sizeof( buf ), pFormat, args );
		va_end( args );
		time_t now = time( NULL );
		struct tm tmv;
#ifdef _WIN32
		localtime_s( &tmv, &now );
#else
		localtime_r( &now, &tmv );
#endif
		char stamp[64];
		strftime( stamp, sizeof( stamp ), "%Y-%m-%d %H:%M:%S", &tmv );
		FILE *f = fopen( Path().c_str(), "a" );
		if ( f )
		{
			fprintf( f, "[%s] %s\n", stamp, buf );
			fclose( f );
		}
	}
}
