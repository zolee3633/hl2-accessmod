#pragma once
// Mozgásvégrehajtás CreateMove/CUserCmd úton (0.9.3).
//
// Miért nem +forward konzolparancs: a felhasználó 0.9.2 tesztjében az
// odavezetés bemondta a célt, de a karakter nem indult el. A
// +forward/+moveleft stb. kbutton-parancsok a konzolparancs-pufferen át
// mennek, és a tapasztalat szerint nem megbízhatóan állítják be a
// CUserCmd gombjait/mozgásmezőit minden állapotban. A megbízható út:
// a CInput::CreateMove végén (a verified másolat előtt) közvetlenül
// írjuk a CUserCmd mezőit: buttons (IN_* bitek), forwardmove,
// sidemove, viewangles. Ez a fejléc a motorfüggetlen logika: a kliens
// képkockánként beállítja a kívánt állapotot (State), a CreateMove
// hook pedig Apply()-jal ráírja a parancsra.
namespace AccessModMove
{
	// IN_* gombbitek (game/shared/in_buttons.h értékei).
	enum Button
	{
		BTN_ATTACK  = ( 1 << 0 ),
		BTN_JUMP    = ( 1 << 1 ),
		BTN_DUCK    = ( 1 << 2 ),
		BTN_FORWARD = ( 1 << 3 ),
		BTN_BACK    = ( 1 << 4 ),
		BTN_USE     = ( 1 << 5 ),
		BTN_LEFT    = ( 1 << 7 ),
		BTN_RIGHT   = ( 1 << 8 ),
		BTN_MOVELEFT  = ( 1 << 9 ),
		BTN_MOVERIGHT = ( 1 << 10 ),
		BTN_ATTACK2 = ( 1 << 11 ),
		BTN_SPEED   = ( 1 << 17 ),
		BTN_WALK    = ( 1 << 18 )
	};

	// Sebességek a CUserCmd mozgásmezőihez (cl_forwardspeed /
	// cl_sidespeed alapértéke 400-450; a motor a játékos
	// maxsebességére korlátoz).
	const float kForwardSpeed = 400.0f;
	const float kSideSpeed = 400.0f;
	const float kWalkSpeed = 160.0f;

	// A navigáció/akciósegítség által kért mozgásállapot egy
	// képkockára. Alapból minden hamis = nincs beavatkozás.
	struct State
	{
		bool forward;
		bool back;
		bool strafeLeft;
		bool strafeRight;
		bool jump;
		bool duck;
		bool use;
		bool walk;    // lassú haladás cél közelében
		bool attack;  // gravity gun tolás / lövés
		bool attack2; // gravity gun húzás
		bool speed;   // sprint
		bool hasDesiredYaw;
		float desiredYawDeg;

		State()
			: forward( false ), back( false ), strafeLeft( false ),
			  strafeRight( false ), jump( false ), duck( false ),
			  use( false ), walk( false ), attack( false ), attack2( false ), speed( false ),
			  hasDesiredYaw( false ), desiredYawDeg( 0.0f ) {}

		bool Any() const
		{
			return forward || back || strafeLeft || strafeRight ||
				jump || duck || use || walk || attack || attack2 || speed ||
				hasDesiredYaw;
		}
		void Clear() { *this = State(); }
	};

	// Ráírja a kívánt állapotot a CUserCmd mezőire. Csak akkor nyúl
	// hozzá, ha van aktív kérés, hogy kézi játék közben ne írja
	// felül a játékos saját bevitelét. Visszatérés: történt-e írás.
	inline bool Apply( const State &s, int &buttons,
		float &forwardMove, float &sideMove )
	{
		if ( !s.Any() )
			return false;
		if ( s.forward )
		{
			buttons |= BTN_FORWARD;
			forwardMove = s.walk ? kWalkSpeed : kForwardSpeed;
		}
		if ( s.back )
		{
			buttons |= BTN_BACK;
			forwardMove = -kForwardSpeed;
		}
		if ( s.strafeLeft )
		{
			buttons |= BTN_MOVELEFT;
			sideMove = -kSideSpeed;
		}
		if ( s.strafeRight )
		{
			buttons |= BTN_MOVERIGHT;
			sideMove = kSideSpeed;
		}
		if ( s.jump )    buttons |= BTN_JUMP;
		if ( s.duck )    buttons |= BTN_DUCK;
		if ( s.use )     buttons |= BTN_USE;
		if ( s.walk )    buttons |= BTN_WALK;
		if ( s.attack ) buttons |= BTN_ATTACK;
		if ( s.attack2 ) buttons |= BTN_ATTACK2;
		if ( s.speed ) buttons |= BTN_SPEED;
		return true;
	}
}
