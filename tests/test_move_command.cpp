// CreateMove mozgásparancs egységtesztje (motorfüggetlen).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_move_command.cpp -o /tmp/test_move_command && /tmp/test_move_command
#include <cassert>
#include <cstdio>
#include "move_command.h"

using namespace AccessModMove;

int main()
{
	// Üres állapot: nincs beavatkozás, a játékos bevitele marad.
	{
		State s;
		int buttons = BTN_ATTACK;
		float fwd = 12.0f, side = -3.0f;
		assert( !Apply( s, buttons, fwd, side ) );
		assert( buttons == BTN_ATTACK );
		assert( fwd == 12.0f && side == -3.0f );
	}
	// Előre: IN_FORWARD bit + forwardmove.
	{
		State s;
		s.forward = true;
		int buttons = 0;
		float fwd = 0.0f, side = 0.0f;
		assert( Apply( s, buttons, fwd, side ) );
		assert( buttons & BTN_FORWARD );
		assert( fwd == kForwardSpeed );
		assert( side == 0.0f );
	}
	// Lassú haladás: IN_WALK + kisebb sebesség.
	{
		State s;
		s.forward = true;
		s.walk = true;
		int buttons = 0;
		float fwd = 0.0f, side = 0.0f;
		Apply( s, buttons, fwd, side );
		assert( buttons & BTN_FORWARD );
		assert( buttons & BTN_WALK );
		assert( fwd == kWalkSpeed );
	}
	// Oldalazás, ugrás, guggolás, használat, gravity gun húzás.
	{
		State s;
		s.strafeLeft = true;
		s.jump = true;
		s.duck = true;
		s.use = true;
		s.attack2 = true;
		int buttons = 0;
		float fwd = 0.0f, side = 0.0f;
		Apply( s, buttons, fwd, side );
		assert( buttons & BTN_MOVELEFT );
		assert( buttons & BTN_JUMP );
		assert( buttons & BTN_DUCK );
		assert( buttons & BTN_USE );
		assert( buttons & BTN_ATTACK2 );
		assert( side == -kSideSpeed );
	}
	{
		State s;
		s.strafeRight = true;
		s.back = true;
		int buttons = 0;
		float fwd = 0.0f, side = 0.0f;
		Apply( s, buttons, fwd, side );
		assert( buttons & BTN_MOVERIGHT );
		assert( buttons & BTN_BACK );
		assert( side == kSideSpeed );
		assert( fwd == -kForwardSpeed );
	}
	// Clear után újra nincs beavatkozás.
	{
		State s;
		s.forward = true;
		s.Clear();
		assert( !s.Any() );
	}
	std::printf( "test_move_command: OK\n" );
	return 0;
}
