// Egységteszt a motorfüggetlen beszédsorra (Linuxon is fordítható).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_speech_queue.cpp -o /tmp/test_speech_queue && /tmp/test_speech_queue
#include "speech_queue.h"
#include <cassert>
#include <iostream>

using namespace AccessModSpeechQueue;

int main()
{
	Queue q;
	std::string text;
	int prio = -1;

	assert( !q.HasPending() );
	assert( !q.PopNext( text, prio ) );

	// Háttérüzenet, majd kritikus: a kritikus szólal meg előbb.
	q.Push( "felirat", PRIO_BACKGROUND );
	q.Push( "veszely", PRIO_CRITICAL );
	assert( q.PopNext( text, prio ) );
	assert( text == "veszely" && prio == PRIO_CRITICAL );
	assert( q.PopNext( text, prio ) );
	assert( text == "felirat" && prio == PRIO_BACKGROUND );

	// Kategóriánként csak a legfrissebb él.
	q.Push( "regi allapot", PRIO_STATUS );
	q.Push( "uj allapot", PRIO_STATUS );
	assert( q.PopNext( text, prio ) );
	assert( text == "uj allapot" );
	assert( !q.HasPending() );

	// Prioritássorrend: válasz a háttér előtt, állapot a válasz előtt.
	q.Push( "hatter", PRIO_BACKGROUND );
	q.Push( "valasz", PRIO_RESPONSE );
	q.Push( "allapot", PRIO_STATUS );
	assert( q.PopNext( text, prio ) && text == "allapot" );
	assert( q.PopNext( text, prio ) && text == "valasz" );
	assert( q.PopNext( text, prio ) && text == "hatter" );

	// Clear mindent eldob.
	q.Push( "x", PRIO_CRITICAL );
	q.Clear();
	assert( !q.HasPending() );

	std::cout << "test_speech_queue: OK\n";
	return 0;
}
