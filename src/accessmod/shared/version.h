// AccessMod verziószám és frissítésellenőrzés (motorfüggetlen,
// egységtesztelhető).
//
// A verziószám egyetlen helyen él (ACCESSMOD_VERSION); a telepítő, a
// csomagoló és a CI ugyanezt a számot kapja paraméterként, a mod pedig
// induláskor naplózza és bemondja, a bemondott menü főcímében is
// szerepel, így a felhasználó mindig tudja, melyik verzió fut, és
// hibajelentéshez is meg tudja adni.
//
// Frissítésellenőrzés: a közzétett verziófájl (GitHub release asset:
// accessmod_latest_version.txt) egyszerű kulcs=érték szöveg:
//   version=0.10.2
//   url=https://github.com/<tulajdonos>/<repo>/releases/latest
//   notes_hu=Rövid magyar leírás az újdonságokról.
// A letöltést M0-ban nem a mod végzi (a Source kliensben nincs kész
// HTTP-kliens): a fájlt a telepítő vagy a felhasználó töltheti le a mod
// cfg mappájába, a mod pedig helyben hasonlítja össze a futó
// verzióval, és csak bemondott értesítést ad. A frissítés soha nem
// történik meg a felhasználó jóváhagyása nélkül: a mod nem tölt le és
// nem telepít semmit magától, internet/fájl nélkül csendben kihagyja
// az ellenőrzést. A hálózati letöltés későbbi mérföldkő, ugyanezzel a
// döntési logikával.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>

#define ACCESSMOD_VERSION "0.10.2"

namespace AccessModVersion
{
	inline const char *Current() { return ACCESSMOD_VERSION; }

	// "0.6.0" -> major/minor/patch. Hiányzó részek 0-k; a számok utáni
	// utótag (pl. "0.6.0-beta") figyelmen kívül marad. Hibás bemenetre
	// (nincs szám az elején) false.
	inline bool Parse( const std::string &text, int &major, int &minor, int &patch )
	{
		major = minor = patch = 0;
		size_t i = 0;
		while ( i < text.size() && ( text[i] == ' ' || text[i] == '\t' ||
			text[i] == 'v' || text[i] == 'V' ) )
			++i;
		if ( i >= text.size() || text[i] < '0' || text[i] > '9' )
			return false;
		int parts[3] = { 0, 0, 0 };
		for ( int p = 0; p < 3; ++p )
		{
			if ( i >= text.size() || text[i] < '0' || text[i] > '9' )
				break;
			parts[p] = atoi( text.c_str() + i );
			while ( i < text.size() && text[i] >= '0' && text[i] <= '9' )
				++i;
			if ( i < text.size() && text[i] == '.' )
				++i;
			else
				break;
		}
		major = parts[0]; minor = parts[1]; patch = parts[2];
		return true;
	}

	// -1 ha a < b, 0 ha egyenlő, 1 ha a > b. Értelmezhetetlen verzió
	// esetén 0 (nem jelzünk frissítést bizonytalan adatra).
	inline int Compare( const std::string &a, const std::string &b )
	{
		int aMaj, aMin, aPat, bMaj, bMin, bPat;
		if ( !Parse( a, aMaj, aMin, aPat ) || !Parse( b, bMaj, bMin, bPat ) )
			return 0;
		if ( aMaj != bMaj ) return aMaj < bMaj ? -1 : 1;
		if ( aMin != bMin ) return aMin < bMin ? -1 : 1;
		if ( aPat != bPat ) return aPat < bPat ? -1 : 1;
		return 0;
	}

	inline bool IsNewer( const std::string &candidate, const std::string &current )
	{
		return Compare( candidate, current ) > 0;
	}

	struct LatestInfo
	{
		std::string version;
		std::string url;
		std::string notesHu;
		bool valid;
		LatestInfo() : valid( false ) {}
	};

	inline std::string Trim( const std::string &s )
	{
		size_t b = 0, e = s.size();
		while ( b < e && ( s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n' ) ) ++b;
		while ( e > b && ( s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n' ) ) --e;
		return s.substr( b, e - b );
	}

	// A közzétett verziófájl értelmezése. Ismeretlen kulcsokat és
	// megjegyzéssorokat (# vagy //) kihagy; érvényes, ha van
	// értelmezhető version= sor.
	inline LatestInfo ParseLatestFile( const std::string &text )
	{
		LatestInfo info;
		size_t pos = 0;
		while ( pos <= text.size() )
		{
			size_t nl = text.find( '\n', pos );
			std::string line = Trim( text.substr( pos,
				nl == std::string::npos ? std::string::npos : nl - pos ) );
			pos = ( nl == std::string::npos ) ? text.size() + 1 : nl + 1;
			if ( line.empty() || line[0] == '#' ||
				( line.size() > 1 && line[0] == '/' && line[1] == '/' ) )
				continue;
			size_t eq = line.find( '=' );
			if ( eq == std::string::npos )
				continue;
			std::string key = Trim( line.substr( 0, eq ) );
			std::string value = Trim( line.substr( eq + 1 ) );
			if ( key == "version" ) info.version = value;
			else if ( key == "url" ) info.url = value;
			else if ( key == "notes_hu" ) info.notesHu = value;
		}
		int maj, min, pat;
		info.valid = Parse( info.version, maj, min, pat );
		return info;
	}

	enum UpdateDecision
	{
		UPDATE_DISABLED = 0,   // az ellenőrzés ki van kapcsolva
		UPDATE_NO_DATA,        // nincs/hibás verziófájl: csendben kihagyjuk
		UPDATE_UP_TO_DATE,     // a futó verzió a legfrissebb (vagy újabb)
		UPDATE_AVAILABLE,      // új verzió érhető el: értesítés jár
	};

	struct UpdateResult
	{
		UpdateDecision decision;
		std::string latestVersion;
		std::string messageHu; // bemondandó szöveg; üres, ha csendben maradunk
		UpdateResult() : decision( UPDATE_NO_DATA ) {}
	};

	// Döntés a frissítésértesítésről. alreadyNotifiedVersion: az a
	// verzió, amelyről a felhasználó már értesítést kapott ebben a
	// futásban/menetben; ugyanarról nem szólunk újra. A frissítés
	// telepítése mindig a felhasználó döntése, ez a logika csak
	// értesítést készít elő.
	inline UpdateResult DecideUpdate( bool checkEnabled,
		const std::string &currentVersion,
		const std::string &latestFileText,
		const std::string &alreadyNotifiedVersion )
	{
		UpdateResult r;
		if ( !checkEnabled )
		{
			r.decision = UPDATE_DISABLED;
			return r;
		}
		LatestInfo info = ParseLatestFile( latestFileText );
		if ( !info.valid )
		{
			r.decision = UPDATE_NO_DATA;
			return r;
		}
		r.latestVersion = info.version;
		if ( !IsNewer( info.version, currentVersion ) )
		{
			r.decision = UPDATE_UP_TO_DATE;
			return r;
		}
		r.decision = UPDATE_AVAILABLE;
		if ( !alreadyNotifiedVersion.empty() &&
			Compare( info.version, alreadyNotifiedVersion ) == 0 )
			return r; // erről már szóltunk, nem ismételjük
		char buf[1024];
		snprintf( buf, sizeof( buf ),
			"Új AccessMod verzió érhető el: %s. A telepített verziód: %s.%s%s "
			"A frissítés nem kötelező, és nem történik meg magától: a "
			"telepítőt vagy a hordozható zipet a README frissítési "
			"fejezete alapján tudod letölteni és futtatni. A "
			"beállításaid, billentyűprofilod és mentéseid frissítéskor "
			"megmaradnak.",
			info.version.c_str(), currentVersion.c_str(),
			info.notesHu.empty() ? "" : " Újdonság: ",
			info.notesHu.c_str() );
		r.messageHu = buf;
		return r;
	}

	// Bemondandó verziószöveg a menübe és az accessmod_version parancshoz.
	inline std::string AnnounceText()
	{
		return std::string( "AccessMod verzió: " ) + Current() + ".";
	}
}
