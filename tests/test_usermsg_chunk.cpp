// User message darabolás egységtesztje (0.9.7).
// A Source user message korlátja 255 bájt; minden darabnak a
// biztonságos 220 bájtos hasznos teher alatt kell maradnia.
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "../src/accessmod/shared/usermsg_chunk.h"

using namespace AccessModUserMsg;

int main()
{
	// Csonkolás UTF-8 határon: ékezetet nem vágunk ketté.
	std::string hu = "üdítőautomata";
	std::string t = TruncateBytes( hu, 3 );
	assert( t.size() <= 3 );
	assert( TruncateBytes( "abc", 10 ) == "abc" );

	// 96 szkennerobjektum hosszú stringekkel: több darab, mindegyik
	// a korlát alatt, minden objektum pontosan egyszer szerepel.
	std::vector<int> sizes;
	for ( int i = 0; i < 96; ++i )
		sizes.push_back( ScanObjectBytes(
			"prop_physics_multiplayer_long_class_name",
			"nagyon_hosszu_entitasnev_a_palyabol_12345",
			"models/props_c17/furniture_long_model_name.mdl" ) );
	std::vector<std::pair<size_t, size_t> > chunks =
		PlanChunks( sizes, 5 );
	assert( chunks.size() > 1 );
	size_t covered = 0;
	for ( size_t c = 0; c < chunks.size(); ++c )
	{
		int used = 5;
		for ( size_t i = chunks[c].first; i < chunks[c].second; ++i )
			used += sizes[i];
		assert( used <= kMaxPayloadBytes );
		covered += chunks[c].second - chunks[c].first;
		if ( c > 0 )
			assert( chunks[c].first == chunks[c - 1].second );
	}
	assert( covered == 96 );

	// 64 útpont: darabolva is korlát alatt.
	std::vector<int> wp( 64, kWaypointBytes );
	chunks = PlanChunks( wp, 24 );
	assert( chunks.size() > 1 );
	for ( size_t c = 0; c < chunks.size(); ++c )
	{
		int used = 24 + (int)( chunks[c].second - chunks[c].first )
			* kWaypointBytes;
		assert( used <= kMaxPayloadBytes );
	}

	// Üres lista: egy üres darab (a kliens így is kap választ).
	chunks = PlanChunks( std::vector<int>(), 5 );
	assert( chunks.size() == 1 && chunks[0].first == 0
		&& chunks[0].second == 0 );

	// Egyetlen elem sem lépheti túl önmagában a korlátot csonkolva.
	assert( ScanObjectBytes(
		std::string( 200, 'a' ), std::string( 200, 'b' ),
		std::string( 200, 'c' ) ) + 5 <= kMaxPayloadBytes );
	assert( TargetRowBytes( std::string( 200, 'a' ),
		std::string( 200, 'b' ) ) + 5 <= kMaxPayloadBytes );

	std::printf( "test_usermsg_chunk OK\n" );
	return 0;
}
