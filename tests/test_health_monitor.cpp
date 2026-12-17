// Egységteszt az alacsony életerő figyelmeztetés állapotgépére
// (Linuxon is fordítható).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_health_monitor.cpp -o /tmp/test_health_monitor && /tmp/test_health_monitor
#include "health_monitor.h"
#include <cassert>
#include <iostream>

using namespace AccessModHealth;

int main()
{
	Monitor m; // alap küszöbök: 50 / 30 / 15, ismétlés 10 HP csökkenéskor

	// Teljes életerőnél csend.
	assert( m.Update( 100 ) == EVENT_NONE );
	assert( m.Update( 51 ) == EVENT_NONE );

	// Küszöb átlépésekor jelez, utána nem spammel.
	assert( m.Update( 50 ) == EVENT_WARN );
	assert( m.Update( 49 ) == EVENT_NONE );
	assert( m.Update( 45 ) == EVENT_NONE );

	// Jelentős további csökkenés ugyanazon a szinten: újra jelez.
	assert( m.Update( 40 ) == EVENT_WARN ); // 50 - 10
	assert( m.Update( 39 ) == EVENT_NONE );

	// Veszély- és kritikus szint.
	assert( m.Update( 30 ) == EVENT_DANGER );
	assert( m.Update( 25 ) == EVENT_NONE );
	assert( m.Update( 15 ) == EVENT_CRITICAL );
	assert( m.Update( 10 ) == EVENT_NONE );
	assert( m.Update( 5 ) == EVENT_CRITICAL ); // 15 - 10

	// Gyógyuláskor a szint visszaáll; újabb csökkenés újra jelez.
	assert( m.Update( 80 ) == EVENT_NONE );
	assert( m.Level() == EVENT_NONE );
	assert( m.Update( 45 ) == EVENT_WARN );
	assert( m.Update( 20 ) == EVENT_DANGER );

	// Szinten belüli gyógyulás után a jelentős csökkenés újra jelez.
	assert( m.Update( 29 ) == EVENT_NONE );  // veszélyszinten belül gyógyult
	assert( m.Update( 19 ) == EVENT_DANGER ); // 29 - 10

	// Halál után tiszta lappal indul.
	assert( m.Update( 0 ) == EVENT_NONE );
	assert( m.Level() == EVENT_NONE );
	assert( m.Update( 100 ) == EVENT_NONE );
	assert( m.Update( 10 ) == EVENT_CRITICAL ); // nagy zuhanás: egyből kritikus

	// Állítható küszöbök.
	Monitor m2;
	m2.Configure( 70, 40, 20, 5 );
	assert( m2.Update( 71 ) == EVENT_NONE );
	assert( m2.Update( 70 ) == EVENT_WARN );
	assert( m2.Update( 66 ) == EVENT_NONE );
	assert( m2.Update( 65 ) == EVENT_WARN ); // 70 - 5
	assert( m2.Update( 40 ) == EVENT_DANGER );
	assert( m2.Update( 20 ) == EVENT_CRITICAL );

	// Hibás sorrendű küszöbök normalizálása (nem okoz spamet).
	Monitor m3;
	m3.Configure( 20, 80, 90, 10 ); // normalizálva: 20 / 20 / 20
	assert( m3.Update( 100 ) == EVENT_NONE );
	assert( m3.Update( 21 ) == EVENT_NONE );
	assert( m3.Update( 20 ) == EVENT_CRITICAL );
	assert( m3.Update( 19 ) == EVENT_NONE );

	// Reset pályaváltáskor.
	m3.Reset();
	assert( m3.Level() == EVENT_NONE );
	assert( m3.Update( 20 ) == EVENT_CRITICAL );

	std::cout << "test_health_monitor: OK\n";
	return 0;
}
