// Bemondott menü billentyűinek képkockánkénti lekérdezése (polling).
//
// A Source főmenü/GameUI felületén a bindelt konzolparancsok nem jutnak
// el a klienshez, ezért a menübillentyűket (alapból F2/F3/F4/F5) a
// kliens az IInputSystem segítségével minden képkockán lekérdezi.
// Játékon belül viszont a bind is elsül ugyanarra a lenyomásra, ezért
// a két út közös ponton találkozik, és a lenyomás poll-tickje alapján
// szűrjük a duplikátumot: ugyanaz a fizikai lenyomás (azonos
// GetButtonPressedTick érték) csak egyszer hajtódik végre, akár a
// polling, akár a bind érkezik előbb. A gyors egymás utáni lenyomások
// különböző tickkel érkeznek, azokat nem nyeli el a szűrés.
//
// Ez a fejléc motorfüggetlen, így Linuxon is tesztelhető
// (tests/test_menu_key_poll.cpp).
#pragma once

namespace AccessModMenuKeys
{
	// Új lenyomás-e a polling szempontjából? A 0 tick azt jelenti,
	// hogy a billentyűt még soha nem nyomták meg.
	inline bool IsNewPress( int pressedTick, int lastHandledTick )
	{
		return pressedTick > 0 && pressedTick > lastHandledTick;
	}

	// Ugyanannak a lenyomásnak a második érkezése-e (bind a polling
	// után vagy fordítva)? Csak friss lenyomásra igaz: a konzolból
	// kézzel beírt parancs régi tickkel érkezik, azt nem szűrjük.
	inline bool IsSamePressDuplicate( int pressedTick, int lastHandledTick,
		int pollTick )
	{
		if ( pressedTick <= 0 || pressedTick != lastHandledTick )
			return false;
		int age = pollTick - pressedTick;
		return age >= 0 && age <= 60;
	}
}
