// User message darabolás motorfüggetlen logikája (0.9.7).
//
// GYÖKÉROK: a Source motor user message-jei legfeljebb 255 bájtosak
// (MAX_USER_MSG_DATA); a korlátot túllépő üzenetet a motor csendben
// eldobja. A szkenner pillanatképe (akár 96 objektum, objektumonként
// 3 string + 6 float) és az útvonal (akár 64 útpont) ezt sokszorosan
// túllépte, ezért a V szkenner "nem talált semmit", az odavezetés
// útvonala nem érkezett meg, az automission pedig a függő
// útvonalválaszra várva semmit nem csinált. A kis jelenetüzenetek
// azért működtek, mert belefértek a korlátba.
//
// Megoldás: minden nagy üzenetet darabokra (chunk) bontunk, darabonként
// legfeljebb kMaxPayloadBytes hasznos teherrel, sorszámmal és
// darabszámmal; a kliens összefűzi őket. A stringeket csonkoljuk,
// hogy egyetlen objektum se lépje túl a darabkorlátot.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace AccessModUserMsg
{
	// Biztonságos hasznos teher darabonként: a 255 bájtos motor-
	// korlátból levonjuk az üzenetnév és a fejléc helyét.
	static const int kMaxPayloadBytes = 220;

	// String csonkolása bájtban (UTF-8 határt nem vágunk ketté:
	// ha a vágáspont folytatóbájtra esik, visszalépünk).
	inline std::string TruncateBytes( const std::string &s, size_t maxBytes )
	{
		if ( s.size() <= maxBytes )
			return s;
		size_t n = maxBytes;
		while ( n > 0 && ( (unsigned char)s[n] & 0xC0 ) == 0x80 )
			--n;
		return s.substr( 0, n );
	}

	// Egy szkennerobjektum becsült üzenetmérete bájtban a csonkolt
	// stringekkel: id(2) + 3 string(+1) + health(2) + maxHealth(2)
	// + flags(1) + 6 float(24).
	inline int ScanObjectBytes( const std::string &className,
		const std::string &entityName, const std::string &modelName )
	{
		return 2 + (int)TruncateBytes( className, 31 ).size() + 1
			+ (int)TruncateBytes( entityName, 31 ).size() + 1
			+ (int)TruncateBytes( modelName, 47 ).size() + 1
			+ 2 + 2 + 1 + 24;
	}

	// Darabolás: az elemek mérete alapján [kezdő, vég) tartományok,
	// fejlécméretet is beszámítva. Egyetlen túlméretes elem is saját
	// darabot kap (a hívó csonkolással tartja korlát alatt).
	inline std::vector<std::pair<size_t, size_t> > PlanChunks(
		const std::vector<int> &itemBytes, int headerBytes,
		int maxPayload = kMaxPayloadBytes )
	{
		std::vector<std::pair<size_t, size_t> > chunks;
		size_t start = 0;
		int used = headerBytes;
		for ( size_t i = 0; i < itemBytes.size(); ++i )
		{
			if ( i > start && used + itemBytes[i] > maxPayload )
			{
				chunks.push_back( std::make_pair( start, i ) );
				start = i;
				used = headerBytes;
			}
			used += itemBytes[i];
		}
		if ( start < itemBytes.size() || chunks.empty() )
			chunks.push_back( std::make_pair( start, itemBytes.size() ) );
		return chunks;
	}

	// Útpont mérete: 3 float + kind byte.
	static const int kWaypointBytes = 13;
	// Célpontjelölt mérete csonkolt stringekkel:
	// id(2) + 2 string(+1) + health(2) + maxHealth(2) + flags(1)
	// + 5 float(20).
	inline int TargetRowBytes( const std::string &className,
		const std::string &entityName )
	{
		return 2 + (int)TruncateBytes( className, 31 ).size() + 1
			+ (int)TruncateBytes( entityName, 31 ).size() + 1
			+ 2 + 2 + 1 + 20;
	}
}
