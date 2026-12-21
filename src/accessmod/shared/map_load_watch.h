// Pályabetöltés figyelése: ha a menüből indított pálya (új játék,
// fejezet, folytatás) nem töltődik be, a felhasználónak hallania kell,
// mi történt, nem csendet. A kliens képkockánként eteti ezt az
// állapotgépet a motor MapLoadFailed jelzésével; a betöltés sikerét a
// LevelInit jelzi (LevelLoaded).
//
// A MapLoadFailed jelzést csak türelmi idő után vesszük komolyan, mert
// az előző sikertelen betöltés jelzése az új parancs után még rövid
// ideig igaz maradhat. Ha sem siker, sem hibajelzés nem érkezik a
// határidőig, időtúllépést jelzünk (pl. a betöltés elakadt, vagy a
// pálya fájlja hiányzik és a motor csendben a főmenüben maradt).
//
// Ez a fejléc motorfüggetlen, így Linuxon is tesztelhető
// (tests/test_map_load_watch.cpp).
#pragma once

#include <string>

namespace AccessModMapWatch
{
	enum Result
	{
		RESULT_NONE = 0,	// még várunk
		RESULT_FAILED,		// a motor hibát jelzett
		RESULT_TIMEOUT		// határidőig nem töltődött be
	};

	class Watch
	{
	public:
		Watch() : m_pending( false ), m_elapsed( 0.0f ) {}

		// Figyelés indítása pályaindító parancs kiadásakor. A label a
		// bemondáshoz használt emberi név (pl. "Half-Life 2").
		void Start( const std::string &map, const std::string &label )
		{
			m_pending = true;
			m_map = map;
			m_label = label;
			m_elapsed = 0.0f;
		}

		void Clear()
		{
			m_pending = false;
			m_map.clear();
			m_label.clear();
			m_elapsed = 0.0f;
		}

		bool IsPending() const { return m_pending; }
		const std::string &Map() const { return m_map; }
		const std::string &Label() const { return m_label; }
		float Elapsed() const { return m_elapsed; }

		// Képkockánkénti frissítés. mapLoadFailed a motor jelzése.
		Result Update( float frametime, bool mapLoadFailed )
		{
			if ( !m_pending )
				return RESULT_NONE;
			if ( frametime > 0.0f )
				m_elapsed += frametime;
			if ( mapLoadFailed && m_elapsed >= FailureGraceSeconds() )
			{
				m_pending = false;
				return RESULT_FAILED;
			}
			if ( m_elapsed >= TimeoutSeconds() )
			{
				m_pending = false;
				return RESULT_TIMEOUT;
			}
			return RESULT_NONE;
		}

		// Pálya betöltődött (LevelInit). Igaz, ha ez a várt pálya volt
		// (vagy folytatásnál bármelyik valódi pálya); ilyenkor a
		// figyelés lezárul. A háttérpálya (background*) nem számít
		// sikernek: az a főmenü háttere.
		bool LevelLoaded( const std::string &mapName )
		{
			if ( !m_pending || mapName.empty() )
				return false;
			if ( mapName.compare( 0, 10, "background" ) == 0 )
				return false;
			if ( !m_map.empty() && mapName != m_map )
				return false;
			m_pending = false;
			return true;
		}

		// A hibajelzést ennyi másodperc után vesszük komolyan.
		static float FailureGraceSeconds() { return 3.0f; }
		// Ennyi idő után bemondjuk, hogy a pálya nem töltődött be. A
		// betöltőképernyő alatt a képkocka-frissítés szünetelhet, ezért
		// ez inkább "aktív várakozási" idő, nem falióra.
		static float TimeoutSeconds() { return 25.0f; }

	private:
		bool m_pending;
		std::string m_map;
		std::string m_label;
		float m_elapsed;
	};

}
