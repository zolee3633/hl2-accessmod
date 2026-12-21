// Automission mód motorfüggetlen állapotgépe (0.9.6).
//
// Kapcsolható mód (alapból kikapcsolva, a kézi mód az alapértelmezett):
// G egyszeri megnyomására a mod végigvezet a küldetéspontokon:
// célfeloldás, odavezetés, megérkezéskor automatikus folytatás a
// következő ponttal, akciópontoknál a B rész-lépései, jelenet alatt
// szünet és folytatás, harcban megállás és átadás a játékosnak
// bemondással, G újraindításával leállítás. A kézi segítségek
// (G/B/V/O/E) automission nélkül változatlanul működnek; kézi
// beavatkozás (mozgásbillentyű, B) leállítja az automissiont.
#pragma once
#include <string>

namespace AccessModAutoMission
{
	enum Decision
	{
		DECIDE_NONE = 0,
		DECIDE_START_STEP,     // indítsd az aktuális lépés akciósorát
		DECIDE_ADVANCE,        // lépj a következő küldetéspontra és indítsd
		DECIDE_WAIT_SCENE,     // jelenet zajlik: várj, utána folytasd
		DECIDE_HANDOVER_COMBAT,// harc: állj meg, add át a játékosnak
		DECIDE_STOP_DONE,      // nincs több lépés: kész
		DECIDE_STOP_FAILED,    // lépés nem sikerült: állj meg, kézi mód
		DECIDE_STOP_NO_STEP,   // nincs küldetésútmutató ezen a pályán
		DECIDE_DISABLED        // automission kikapcsolva: kézi mód
	};

	class Controller
	{
	public:
		Controller()
			: m_enabled( false ), m_running( false ),
			  m_waitingStep( false ), m_scenePaused( false ),
			  m_sceneAnnounced( false ), m_failed( false ) {}

		bool Enabled() const { return m_enabled; }
		bool Running() const { return m_running; }
		bool WaitingStep() const { return m_waitingStep; }
		bool ScenePaused() const { return m_scenePaused; }

		// Menübeli kapcsolás. Kikapcsolás futás közben is leállít.
		std::string SetEnabled( bool on )
		{
			m_enabled = on;
			if ( !on )
			{
				bool wasRunning = m_running;
				m_running = false;
				m_waitingStep = false;
				return wasRunning
					? "Automission mód kikapcsolva és leállítva. "
					  "Kézi mód: G odavezetés, B akciósegítség."
					: "Automission mód kikapcsolva. Kézi mód az "
					  "alapértelmezett: G odavezetés, B akciósegítség.";
			}
			return "Automission mód bekapcsolva. A G billentyű egyszeri "
				"megnyomására végigvezetlek a küldetéspontokon, "
				"jelenet alatt szünetelve. G újraindításával "
				"leállíthatod, mozgásbillentyűvel bármikor átveheted "
				"az irányítást.";
		}

		// G megnyomása automission módban, álló helyzetből.
		Decision Start( bool hasStep, bool combatStep )
		{
			if ( !m_enabled )
				return DECIDE_DISABLED;
			if ( !hasStep )
			{
				m_running = false;
				m_waitingStep = false;
				return DECIDE_STOP_NO_STEP;
			}
			if ( combatStep )
			{
				m_running = false;
				m_waitingStep = false;
				return DECIDE_HANDOVER_COMBAT;
			}
			m_running = true;
			m_waitingStep = true;
			m_failed = false;
			m_sceneAnnounced = false;
			return m_scenePaused ? DECIDE_WAIT_SCENE : DECIDE_START_STEP;
		}

		// G újraindítása vagy kézi beavatkozás: leállítás.
		std::string Stop( const std::string &reasonHu )
		{
			bool wasRunning = m_running;
			m_running = false;
			m_waitingStep = false;
			if ( !wasRunning )
				return "";
			return "Automission leállítva: " + reasonHu +
				" Kézi mód: G odavezetés, B akciósegítség, "
				"F7 feladatbemondás.";
		}

		// Egy lépés akciósora véget ért. success=false esetén nem
		// lépünk tovább vakon: megállunk és kézi módot ajánlunk.
		Decision StepFinished( bool success, bool hasNextStep,
			bool nextCombatStep )
		{
			if ( !m_running )
				return DECIDE_NONE;
			m_waitingStep = false;
			if ( !success || m_failed )
			{
				m_running = false;
				return DECIDE_STOP_FAILED;
			}
			if ( !hasNextStep )
			{
				m_running = false;
				return DECIDE_STOP_DONE;
			}
			if ( nextCombatStep )
			{
				m_running = false;
				return DECIDE_HANDOVER_COMBAT;
			}
			m_waitingStep = true;
			m_sceneAnnounced = false;
			return m_scenePaused ? DECIDE_WAIT_SCENE : DECIDE_ADVANCE;
		}

		void MarkFailed() { m_failed = true; }
		bool Failed() const { return m_failed; }

		// Jelenet-szünet változása. true, ha bemondás kell
		// (szünet kezdete vagy folytatás), egyszer minden váltásnál.
		bool OnScenePauseChanged( bool paused, std::string &announceHu )
		{
			bool changed = paused != m_scenePaused;
			m_scenePaused = paused;
			announceHu.clear();
			if ( !m_running || !changed )
				return false;
			if ( paused )
			{
				if ( m_sceneAnnounced )
					return false;
				m_sceneAnnounced = true;
				announceHu = "Automission: jelenet zajlik, a mozgás "
					"szünetel. A jelenet végén folytatom a következő "
					"küldetésponttal.";
				return true;
			}
			m_sceneAnnounced = false;
			announceHu = "Automission: jelenet vége, folytatom a "
				"küldetést.";
			return true;
		}

		// Térképváltás: az automission fut tovább az új pályán,
		// a függő lépés újraindul (a kliens késleltetve indítja).
		void OnMapChange()
		{
			if ( m_running )
			{
				m_waitingStep = true;
				m_scenePaused = false;
				m_sceneAnnounced = false;
				m_failed = false;
			}
		}

	private:
		bool m_enabled;
		bool m_running;
		bool m_waitingStep;
		bool m_scenePaused;
		bool m_sceneAnnounced;
		bool m_failed;
	};
}
