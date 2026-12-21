// AccessMod beszédszolgáltatás: Tolk (NVDA/JAWS/...) dinamikus betöltéssel,
// SAPI tartalékkal, prioritásos üzenetsorral és üzenettörténettel.
#pragma once
#include <string>
#include "../shared/speech_queue.h"

namespace AccessModSpeech
{
	// pGameDir: a mod mappa (gameinfo.txt helye). A Tolk.dll-t a bin almappából töltjük.
	bool Init( const char *pGameDir );
	void Shutdown();
	void Update(); // képkockánként hívandó: sorban álló üzenetek kimondása

	// UTF-8 szöveg bemondása. interrupt=true megszakítja az aktuális beszédet.
	void Speak( const std::string &utf8Text, int priority = AccessModSpeechQueue::PRIO_STATUS, bool interrupt = false );
	void Stop();
	void RepeatLast();
	// Az üzenettörténet léptetése: -1 = régebbi, +1 = újabb; kimondja a kiválasztottat.
	void HistoryStep( int direction );

	bool IsAvailable();
	bool IsSpeaking(); // a képernyőolvasó éppen beszél-e (Tolk)
	bool HasPending(); // van-e sorban álló, még ki nem mondott üzenet
	const char *ScreenReaderName(); // pl. "NVDA", vagy "" ha nincs
}
