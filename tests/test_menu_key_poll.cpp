// A bemondott menü billentyű-polling dedupe logikájának tesztje:
// ugyanaz a fizikai lenyomás (azonos poll-tick) csak egyszer sülhet el,
// akár a polling, akár a bind érkezik előbb; a gyors ismételt
// lenyomásokat és a kézzel beírt konzolparancsot nem szabad elnyelni.
#include "../src/accessmod/shared/menu_key_poll.h"
#include <cassert>
#include <cstdio>

using namespace AccessModMenuKeys;

int main()
{
	// Még soha nem nyomták meg (0 tick): nem új lenyomás.
	assert( !IsNewPress( 0, 0 ) );
	assert( !IsNewPress( 0, -1 ) );

	// Első lenyomás új, ugyanaz a tick másodszor már nem.
	assert( IsNewPress( 100, 0 ) );
	assert( !IsNewPress( 100, 100 ) );

	// Gyors ismételt lenyomás új tickkel: új lenyomás.
	assert( IsNewPress( 105, 100 ) );

	// Bind a polling után ugyanarra a lenyomásra: duplikátum.
	assert( IsSamePressDuplicate( 100, 100, 100 ) );
	assert( IsSamePressDuplicate( 100, 100, 130 ) );

	// Kézzel beírt konzolparancs régi lenyomás-tickkel: nem duplikátum.
	assert( !IsSamePressDuplicate( 100, 100, 5000 ) );

	// Más lenyomás tickje: nem duplikátum.
	assert( !IsSamePressDuplicate( 105, 100, 105 ) );

	// Soha nem nyomott billentyű: nem duplikátum.
	assert( !IsSamePressDuplicate( 0, 0, 10 ) );

	std::printf( "test_menu_key_poll: OK\n" );
	return 0;
}
