// Prioritasos beszedvarolista - motorfuggetlen, egysegtesztelheto.
// Prioritas: 0=kritikus, 1=allapot, 2=szkenner/menu valasz, 3=hatter.
// Minden kategoriaban csak a legfrissebb uzenet el; a magasabb prioritas
// (kisebb szam) mindig elobb szolal meg.
#pragma once
#include <string>

namespace AccessModSpeechQueue
{
	enum Priority
	{
		PRIO_CRITICAL = 0,
		PRIO_STATUS = 1,
		PRIO_RESPONSE = 2,
		PRIO_BACKGROUND = 3,
		PRIO_COUNT = 4
	};

	class Queue
	{
	public:
		Queue() { Clear(); }

		void Clear()
		{
			for ( int i = 0; i < PRIO_COUNT; ++i )
			{
				m_text[i].clear();
				m_pending[i] = false;
			}
		}

		// true, ha azonnal kimondhato (nincs magasabb prioritású varakozo).
		bool Push( const std::string &text, int priority )
		{
			if ( priority < 0 ) priority = 0;
			if ( priority >= PRIO_COUNT ) priority = PRIO_COUNT - 1;
			m_text[priority] = text;
			m_pending[priority] = true;
			for ( int i = 0; i < priority; ++i )
			{
				if ( m_pending[i] )
					return false;
			}
			return true;
		}

		bool PopNext( std::string &outText, int &outPriority )
		{
			for ( int i = 0; i < PRIO_COUNT; ++i )
			{
				if ( m_pending[i] )
				{
					outText = m_text[i];
					outPriority = i;
					m_pending[i] = false;
					m_text[i].clear();
					return true;
				}
			}
			return false;
		}

		bool HasPending() const
		{
			for ( int i = 0; i < PRIO_COUNT; ++i )
				if ( m_pending[i] ) return true;
			return false;
		}

	private:
		std::string m_text[PRIO_COUNT];
		bool m_pending[PRIO_COUNT];
	};
}
