// Alacsony eletero figyelmeztetes allapotgepe - motorfuggetlen,
// egysegtesztelheto. Szabalyzat:
//  - harom kuszob: figyelmeztetes (alap 50), veszely (30), kritikus (15);
//  - bemondas csak kuszob atlepesekor tortenik, nem minden kepkockaban;
//  - ugyanazon a szinten ujabb bemondas csak jelentos tovabbi csokkeneskor
//    (alapertelmezesben 10 HP) jon;
//  - gyogyulaskor a szint visszaall, igy ujabb csokkeneskor ujra jelez;
//  - halalkor (HP <= 0) az allapot nullazodik, ujraeledeskor tiszta lappal indul.
#pragma once

namespace AccessModHealth
{
	enum Event
	{
		EVENT_NONE = 0,
		EVENT_WARN = 1,     // eletero a figyelmeztetesi kuszob alatt
		EVENT_DANGER = 2,   // eletero a veszelykuszob alatt
		EVENT_CRITICAL = 3  // eletero a kritikus kuszob alatt
	};

	class Monitor
	{
	public:
		Monitor()
			: m_warn( 50 ), m_danger( 30 ), m_critical( 15 ), m_repeatDrop( 10 ),
			  m_level( EVENT_NONE ), m_baselineHealth( -1 )
		{
		}

		// Kuszobok beallitasa (konzolparancsokbol). A sorrendet es a
		// tartomanyt normalizaljuk, hogy hibas beallitas se okozzon spamet.
		void Configure( int warn, int danger, int critical, int repeatDrop )
		{
			m_warn = Clamp( warn, 1, 100 );
			m_danger = Clamp( danger, 1, m_warn );
			m_critical = Clamp( critical, 1, m_danger );
			m_repeatDrop = Clamp( repeatDrop, 1, 50 );
		}

		void Reset()
		{
			m_level = EVENT_NONE;
			m_baselineHealth = -1;
		}

		int Level() const { return m_level; }

		// Kepkockankent hivando az aktualis eleterovel.
		// A visszaadott esemeny alapjan kell bemondani a figyelmeztetest.
		Event Update( int health )
		{
			if ( health <= 0 )
			{
				Reset();
				return EVENT_NONE;
			}

			int level = LevelFor( health );

			if ( level > m_level )
			{
				// Kuszob atlepese lefele: bemondas.
				m_level = level;
				m_baselineHealth = health;
				return (Event)level;
			}

			if ( level < m_level )
			{
				// Gyogyulas: a szint visszaall, csendben. Ujabb csokkeneskor
				// a kuszob ujra jelezni fog.
				m_level = level;
				m_baselineHealth = health;
				return EVENT_NONE;
			}

			// Ugyanaz a szint.
			if ( level == EVENT_NONE )
				return EVENT_NONE;

			if ( health > m_baselineHealth )
			{
				// Szinten beluli gyogyulas: a viszonyitasi pont koveti,
				// hogy a kovetkezo jelentos csokkenes ujra jelezzen.
				m_baselineHealth = health;
				return EVENT_NONE;
			}

			if ( health <= m_baselineHealth - m_repeatDrop )
			{
				// Jelentos tovabbi csokkenes ugyanazon a szinten: ujra jelez.
				m_baselineHealth = health;
				return (Event)level;
			}

			return EVENT_NONE;
		}

	private:
		static int Clamp( int v, int lo, int hi )
		{
			if ( v < lo ) return lo;
			if ( v > hi ) return hi;
			return v;
		}

		int LevelFor( int health ) const
		{
			if ( health <= m_critical ) return EVENT_CRITICAL;
			if ( health <= m_danger ) return EVENT_DANGER;
			if ( health <= m_warn ) return EVENT_WARN;
			return EVENT_NONE;
		}

		int m_warn;
		int m_danger;
		int m_critical;
		int m_repeatDrop;
		int m_level;
		int m_baselineHealth; // az utolso bemondas (vagy gyogyulas) HP-erteke
	};
}
