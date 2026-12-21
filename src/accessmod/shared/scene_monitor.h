// Atvezeto jelenetek (choreographed scene) jelzesenek allapotgepe -
// motorfuggetlen, egysegtesztelheto.
//
// Hatter: a Half-Life 2-ben nincsenek klasszikus, iranyitast elvevo
// cutscene-ek; szkriptelt jelenetek vannak (logic_choreographed_scene /
// scripted_scene entitasok, .vcd koreografiafajlokkal), amelyek alatt a
// jatekos tobbnyire mozoghat es nezhet korbe, mikozben Alyx es masok
// beszelnek es cselekszenek. Ez az allapotgep donti el, melyik jelenetet
// kell kulon bemondani ("Jelenet kezdodik: ...", "Jelenet vege. ..."),
// mikor kell az automatikus odavezetest szuneteltetni, es mikor erdemes
// a beszelot bemondani.
//
// Szuresi szabalyok:
//  - instanced_scripted_scene (NPC egysoros valaszok, reakciok) soha nem
//    szamit atvezeto jelenetnek;
//  - idle/background koreografiak (nevukben "idle" vagy "background")
//    nem jelzendo jelenetek;
//  - bemondasi modok: 0 = ki, 1 = csak az adatbazisban ismert, fontos
//    jelenetek (alapertelmezes), 2 = minden jelenet (annotacios/debug mod);
//  - ugyanaz a jelenet egyszerre tobbszor nem jelentkezik, es a vege utan
//    rovid idon belul ujraindulo (hurkolodo) jelenet nem mondodik be ujra;
//  - beszelobemondas csak bemondott jelenet alatt, beszelo valtasakor,
//    ritkitva (alapbol legalabb 2 masodpercenkent).
#pragma once
#include <map>
#include <string>

namespace AccessModScene
{
	enum EventType
	{
		EVENT_START = 1,
		EVENT_END = 2,
		EVENT_SPEAK = 3
	};

	enum AnnounceMode
	{
		ANNOUNCE_OFF = 0,    // nincs jelenetjelzes
		ANNOUNCE_KNOWN = 1,  // csak adatbazisban ismert, fontos jelenetek
		ANNOUNCE_ALL = 2     // minden koreografialt jelenet (annotaciohoz)
	};

	// Egy jelenet azonositoja: entitasnev + koreografiafajl. Az entitasnev
	// onmagaban nem eleg (ugyanaz az entitas tobb jelenetet is jatszhat),
	// a fajlnev onmagaban sem (ugyanaz a .vcd tobb helyen is szerepelhet).
	inline std::string MakeKey( const std::string &entityName, const std::string &sceneFile )
	{
		return entityName + "|" + sceneFile;
	}

	inline bool ContainsNoCase( const std::string &text, const std::string &needle )
	{
		if ( needle.empty() )
			return false;
		if ( text.size() < needle.size() )
			return false;
		for ( size_t i = 0; i + needle.size() <= text.size(); ++i )
		{
			bool match = true;
			for ( size_t j = 0; j < needle.size(); ++j )
			{
				char a = text[i + j];
				char b = needle[j];
				if ( a >= 'A' && a <= 'Z' ) a = (char)( a - 'A' + 'a' );
				if ( b >= 'A' && b <= 'Z' ) b = (char)( b - 'A' + 'a' );
				if ( a != b ) { match = false; break; }
			}
			if ( match )
				return true;
		}
		return false;
	}

	// Hatterjelenet-e: NPC egysoros valasz vagy idle/background koreografia.
	// Ezeket soha nem mondjuk be atvezeto jelenetkent (naplozni viszont
	// naplozzuk oket, az annotaciohoz).
	inline bool IsBackgroundScene( const std::string &className,
		const std::string &entityName, const std::string &sceneFile )
	{
		if ( className == "instanced_scripted_scene" )
			return true;
		if ( ContainsNoCase( sceneFile, "idle" ) ||
			ContainsNoCase( sceneFile, "background" ) ||
			ContainsNoCase( entityName, "idle" ) ||
			ContainsNoCase( entityName, "background" ) )
			return true;
		return false;
	}

	// Kis jelenet: nag/loop/response/waiting koreográfia. Leírást nem
	// mondunk be és odavezetést nem szüneteltetünk miatta (a naplóban
	// ezek tartották jelenetszünetben az odavezetést), de a beszélőt
	// továbbra is bemondjuk.
	inline bool IsMinorScene( const std::string &entityName,
		const std::string &sceneFile )
	{
		return ContainsNoCase( sceneFile, "nag" ) ||
			ContainsNoCase( sceneFile, "loop" ) ||
			ContainsNoCase( sceneFile, "response" ) ||
			ContainsNoCase( sceneFile, "waiting" ) ||
			ContainsNoCase( sceneFile, "thisway" ) ||
			ContainsNoCase( sceneFile, "cmongordon" ) ||
			ContainsNoCase( entityName, "nag" ) ||
			ContainsNoCase( entityName, "loop" );
	}

	struct Decision
	{
		bool announce;        // bemondando-e az esemeny
		bool guidancePaused;  // szuneteljen-e az automatikus odavezetes
		Decision() : announce( false ), guidancePaused( false ) {}
	};

	class Monitor
	{
	public:
		Monitor()
			: m_mode( ANNOUNCE_KNOWN ), m_pauseGuidance( true ),
			  m_restartSuppressSeconds( 3.0 ), m_speakerThrottleSeconds( 2.0 ),
			  m_lastSpeakerTime( -1000.0 ), m_now( 0.0 )
		{
		}

		void Configure( int mode, bool pauseGuidance )
		{
			if ( mode < ANNOUNCE_OFF ) mode = ANNOUNCE_OFF;
			if ( mode > ANNOUNCE_ALL ) mode = ANNOUNCE_ALL;
			m_mode = mode;
			m_pauseGuidance = pauseGuidance;
		}

		void Reset()
		{
			m_active.clear();
			m_lastEndTime.clear();
			m_lastSpeaker.clear();
			m_lastSpeakerTime = -1000.0;
			m_lastAnnouncedKey.clear();
		}

		// Jelenet indult. known: szerepel-e a jelenetadatbazisban;
		// major: fontos, bemondando jelenet-e (adatbazis "major" mezoje,
		// ismert jelenetnel alapbol igaz). now: masodperc (jatekido).
		Decision OnStart( const std::string &key, bool known, bool major,
			bool background, double now, bool suppressDescription = false,
			bool minor = false, bool pauseGuidance = true )
		{
			m_now = now;
			Decision d;
			if ( background )
				return d;

			bool alreadyActive = m_active.find( key ) != m_active.end();
			ActiveScene &scene = m_active[key];
			bool wasAnnounced = alreadyActive && scene.announced;
			scene.known = known;
			scene.major = major;
			scene.announced = wasAnnounced;
			// Beszélő-követés leírástól függetlenül: ismert jelenet és
			// kis jelenet (nag/loop) alatt is bemondjuk, ki beszél.
			scene.tracked = known || minor;
			scene.pause = known && major && !minor && pauseGuidance;
			if ( !alreadyActive )
				scene.startTime = now;

			bool wantAnnounce = false;
			if ( m_mode == ANNOUNCE_ALL )
				wantAnnounce = true;
			else if ( m_mode == ANNOUNCE_KNOWN && known && major )
				wantAnnounce = true;

			if ( alreadyActive || suppressDescription || minor )
				wantAnnounce = false;

			// Hurkolodo jelenet: a vege utan rovid idon belul ujraindul,
			// nem mondjuk be ujra (de aktivnak szamit, az odavezetes
			// tovabbra is szunetel alatta, ha fontos jelenet).
			std::map<std::string, double>::const_iterator it = m_lastEndTime.find( key );
			if ( wantAnnounce && it != m_lastEndTime.end() &&
				now - it->second < m_restartSuppressSeconds )
				wantAnnounce = false;

			if ( wantAnnounce )
				scene.announced = true;
			if ( wantAnnounce )
			{
				m_lastAnnouncedKey = key;
				m_lastSpeaker.clear();
				m_lastSpeakerTime = -1000.0;
			}
			d.announce = wantAnnounce;
			d.guidancePaused = GuidancePaused();
			return d;
		}

		// Jelenet veget ert (canceled: megszakadt). Csak azt a veget
		// mondjuk be, amelynek a kezdete is bemondodott.
		Decision OnEnd( const std::string &key, bool canceled, double now )
		{
			(void)canceled;
			m_now = now;
			Decision d;
			std::map<std::string, ActiveScene>::iterator it = m_active.find( key );
			if ( it == m_active.end() )
				return d;
			d.announce = it->second.announced;
			m_active.erase( it );
			m_lastEndTime[key] = now;
			d.guidancePaused = GuidancePaused();
			return d;
		}

		// Beszelo sor indult egy jelenetben. true, ha a beszelot be kell
		// mondani: csak bemondott jelenet alatt, beszelo valtasakor,
		// ritkitva.
		bool OnSpeak( const std::string &key, const std::string &actorKey, double now )
		{
			m_now = now;
			std::map<std::string, ActiveScene>::const_iterator it = m_active.find( key );
			if ( it == m_active.end() || !it->second.tracked )
				return false;
			if ( actorKey.empty() || actorKey == m_lastSpeaker )
				return false;
			if ( now - m_lastSpeakerTime < m_speakerThrottleSeconds )
				return false;
			m_lastSpeaker = actorKey;
			m_lastSpeakerTime = now;
			return true;
		}

		bool IsActive() const { return !m_active.empty(); }

		// Képkockánkénti időfrissítés a szünet-időkorláthoz.
		void Tick( double now ) { m_now = now; }

		// Van-e aktiv, fontos jelenet. Az ismert, fontos jelenet akkor is
		// szunetelteti az odavezetest, ha a bemondasa ismetlesvedelem
		// miatt elmaradt (hurkolodo ujraindulas).
		bool MajorSceneActive() const
		{
			for ( std::map<std::string, ActiveScene>::const_iterator it = m_active.begin();
				it != m_active.end(); ++it )
			{
				// Szünet legfeljebb 90 mp: ha a jelenetvég esemény
				// elmarad vagy loop tartja aktívan, az odavezetés
				// ne ragadjon jelenetszünetben (állapot=9 a naplóban).
				if ( it->second.pause &&
					m_now - it->second.startTime < 90.0 )
					return true;
			}
			return false;
		}

		// Az automatikus odavezetest (es a kozelsegalapu lepesvaltast)
		// jelenet alatt szuneteltetni kell, hogy a mod ne vezesse el a
		// jatekost a beszelgetes kozben, es ne lepjen tul koran tovabb.
		bool GuidancePaused() const
		{
			// Kikapcsolt jelenetjelzesnel csendben se szuneteljen.
			return m_pauseGuidance && m_mode != ANNOUNCE_OFF && MajorSceneActive();
		}

		const std::string &LastAnnouncedKey() const { return m_lastAnnouncedKey; }

	private:
		struct ActiveScene
		{
			bool known;
			bool major;
			bool announced; // leírás bemondva
			bool tracked;   // beszélő bemondásához követve
			bool pause;     // odavezetés szünetel alatta
			double startTime;
			ActiveScene() : known( false ), major( false ),
				announced( false ), tracked( false ), pause( false ),
				startTime( 0.0 ) {}
		};

		int m_mode;
		bool m_pauseGuidance;
		double m_restartSuppressSeconds;
		double m_speakerThrottleSeconds;
		std::map<std::string, ActiveScene> m_active;
		std::map<std::string, double> m_lastEndTime;
		std::string m_lastSpeaker;
		double m_lastSpeakerTime;
		double m_now;
		std::string m_lastAnnouncedKey;
	};
}
