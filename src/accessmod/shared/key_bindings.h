// Akadálymentes billentyűbeállítás motorfüggetlen logikája.
//
// A felhasználó egyedül, bemondott menüből szabhatja testre a játék és a
// mod billentyűit: műveletek magyar névvel, aktuális billentyű
// bemondásával, „Nyomd meg az új billentyűt" rögzítéssel, ütközés esetén
// csere / felülírás / mégse választással, NVDA-ütközésre figyelmeztetéssel,
// alapértelmezett kiosztás visszaállításával és cfg-profilba mentéssel.
//
// Ez a fejléc nem függ a Source motortól: a billentyűnevek a Source
// bind-nevek (W, SPACE, MOUSE1, F2, ...), a kliens fordítja őket
// ButtonCode-ra az IInputSystem segítségével, és bind/unbind
// konzolparancsokkal érvényesíti a kiosztást. Így Linuxon is tesztelhető.
#pragma once
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

namespace AccessModKeys
{
	struct ActionDef
	{
		const char *command;    // Source konzolparancs, pl. "+forward"
		const char *nameHu;     // magyar műveletnév bemondáshoz
		const char *categoryHu; // "Játék" vagy "AccessMod"
		const char *defaultKey; // Source billentyűnév, "" = nincs hozzárendelve
	};

	// A beállítható műveletek. A gyorsmentés/gyorsbetöltés alapból nincs
	// hozzárendelve, mert a HL2 alapértelmezett F6/F9 billentyűit az
	// AccessMod állapot- és beszédmegállítás-bemondása használja; aki
	// szeretné, szabad billentyűre teheti őket.
	inline const ActionDef *Actions( int &count )
	{
		static const ActionDef kActions[] = {
			// Játék
			{ "+forward",    "Előre mozgás",              "Játék", "W" },
			{ "+back",       "Hátra mozgás",              "Játék", "S" },
			{ "+moveleft",   "Balra lépés",               "Játék", "A" },
			{ "+moveright",  "Jobbra lépés",              "Játék", "D" },
			{ "+jump",       "Ugrás",                     "Játék", "SPACE" },
			{ "+duck",       "Guggolás",                  "Játék", "CTRL" },
			{ "+use",        "Használat",                 "Játék", "E" },
			{ "+attack",     "Lövés",                     "Játék", "MOUSE1" },
			{ "+attack2",    "Másodlagos támadás",        "Játék", "MOUSE2" },
			{ "+reload",     "Újratöltés",                "Játék", "R" },
			{ "impulse 100", "Zseblámpa",                 "Játék", "F" },
			{ "+speed",      "Futás",                     "Játék", "SHIFT" },
			{ "+walk",       "Lassan járás",              "Játék", "ALT" },
			{ "+zoom",       "Nagyítás",                  "Játék", "Z" },
			{ "invnext",     "Következő fegyver",         "Játék", "MWHEELDOWN" },
			{ "invprev",     "Előző fegyver",             "Játék", "MWHEELUP" },
			{ "lastinv",     "Előző fegyverre váltás",    "Játék", "Q" },
			{ "save quick",  "Gyorsmentés",               "Játék", "" },
			{ "load quick",  "Gyorsbetöltés",             "Játék", "" },
			// AccessMod
			{ "accessmod_menu",           "Menü megnyitása",            "AccessMod", "F2" },
			{ "accessmod_menu_next",      "Menü: következő elem",       "AccessMod", "F3" },
			{ "accessmod_menu_select",    "Menü: kiválasztás",          "AccessMod", "F4" },
			{ "accessmod_menu_back",      "Menü: vissza",               "AccessMod", "F5" },
			{ "accessmod_status",         "Állapot bemondása",          "AccessMod", "F6" },
			{ "accessmod_objective",      "Feladat bemondása",          "AccessMod", "F7" },
			{ "accessmod_hint",           "Segítség kérése",            "AccessMod", "F8" },
			{ "accessmod_speech_stop",    "Beszéd megállítása",         "AccessMod", "F9" },
			{ "accessmod_history_prev",   "Korábbi üzenet",             "AccessMod", "F10" },
			{ "accessmod_history_next",   "Későbbi üzenet",             "AccessMod", "F11" },
			{ "accessmod_objective_next", "Következő küldetéslépés",    "AccessMod", "F12" },
			{ "accessmod_health",         "Életerő bemondása",          "AccessMod", "H" },
			{ "accessmod_scene_repeat",   "Jelenetleírás megismétlése", "AccessMod", "J" },
			// Célzás: T rögzít és léptet, Shift+T az előző célpont
			// (a parancs érzékeli a Shiftet, ezért az előző célpontnak
			// alapból nincs külön billentyűje, de adható neki).
			// A T a HL2-ben legfeljebb a logófújást (spray) írja felül,
			// ami egyjátékos módban nem játékfunkció.
			{ "accessmod_target",         "Célpont rögzítése / következő célpont", "AccessMod", "T" },
			{ "accessmod_target_prev",    "Előző célpont",              "AccessMod", "" },
			{ "accessmod_target_release", "Célpont elengedése",         "AccessMod", "U" },
			{ "accessmod_combat_mode",    "Harcsegítség fokozatának váltása", "AccessMod", "K" },
			// Szkenner és odavezetés. A V egyjátékos módban nem alapfunkció
			// (többjátékosban a +moveup nézőmozgást írja felül), az N a HL2
			// alapkiosztásában szabad, a G többjátékosban a fegyvereldobást
			// (dropprimary) írja felül, egyjátékosban nem játékfunkció.
			// Mindhárom átköthető ebben a menüben. Shift+V: következő
			// objektum (a parancs érzékeli a Shiftet, mint a célzásnál).
			{ "accessmod_scan",           "Környezet áttekintése (szkenner, Shift: következő objektum)", "AccessMod", "V" },
			{ "accessmod_scan_next",      "Szkenner: következő objektum", "AccessMod", "" },
			{ "accessmod_scan_prev",      "Szkenner: előző objektum",    "AccessMod", "" },
			{ "accessmod_scan_filter",    "Szkenner kategóriaszűrő váltása", "AccessMod", "N" },
			{ "accessmod_nav_toggle",     "Automatikus odavezetés indítása / leállítása", "AccessMod", "G" },
			{ "accessmod_nav_stop",       "Automatikus odavezetés leállítása", "AccessMod", "" },
			{ "accessmod_context_action", "Kontextus-akció: rész-lépésekben segít (Shift: diagnosztika)", "AccessMod", "B" },
			{ "accessmod_diagnose",       "Diagnosztika: közeli entitások és célfeloldás", "AccessMod", "I" },
			{ "accessmod_obstacle",       "Mi van előttem: akadály bemondása", "AccessMod", "O" },
		};
		count = (int)( sizeof( kActions ) / sizeof( kActions[0] ) );
		return kActions;
	}

	inline int ActionCount()
	{
		int n = 0;
		Actions( n );
		return n;
	}

	inline int FindAction( const std::string &command )
	{
		int n = 0;
		const ActionDef *defs = Actions( n );
		for ( int i = 0; i < n; ++i )
			if ( command == defs[i].command )
				return i;
		return -1;
	}

	// Billentyűnév normalizálása Source bind-névre (nagybetűs).
	// Ismeretlen nevet változatlanul (nagybetűsítve) ad vissza.
	inline std::string NormalizeKey( const std::string &raw )
	{
		std::string s;
		for ( size_t i = 0; i < raw.size(); ++i )
		{
			unsigned char c = (unsigned char)raw[i];
			if ( c == ' ' || c == '\t' || c == '"' )
				continue;
			s += (char)toupper( c );
		}
		if ( s == "ESCAPE" ) return "ESC";
		if ( s == "CONTROL" || s == "LCONTROL" || s == "RCONTROL" ) return "CTRL";
		if ( s == "LSHIFT" || s == "RSHIFT" ) return "SHIFT";
		if ( s == "LALT" || s == "RALT" ) return "ALT";
		if ( s == "INSERT" ) return "INS";
		if ( s == "DELETE" ) return "DEL";
		if ( s == "PGUP" || s == "PAGEUP" ) return "PGUP";
		if ( s == "PGDN" || s == "PAGEDOWN" ) return "PGDN";
		if ( s == "RETURN" ) return "ENTER";
		if ( s == "BACKSPACE" ) return "BACKSPACE";
		return s;
	}

	// Billentyű magyar neve bemondáshoz, pl. SPACE -> "szóköz".
	inline std::string KeyNameHu( const std::string &rawKey )
	{
		std::string key = NormalizeKey( rawKey );
		if ( key.empty() ) return "nincs hozzárendelve";
		if ( key == "SPACE" ) return "szóköz";
		if ( key == "ESC" ) return "Escape";
		if ( key == "ENTER" ) return "Enter";
		if ( key == "TAB" ) return "Tabulátor";
		if ( key == "BACKSPACE" ) return "Visszatörlés";
		if ( key == "CTRL" ) return "Control";
		if ( key == "SHIFT" ) return "Shift";
		if ( key == "ALT" ) return "Alt";
		if ( key == "CAPSLOCK" ) return "Caps Lock";
		if ( key == "INS" ) return "Insert";
		if ( key == "DEL" ) return "Delete";
		if ( key == "HOME" ) return "Home";
		if ( key == "END" ) return "End";
		if ( key == "PGUP" ) return "Page Up";
		if ( key == "PGDN" ) return "Page Down";
		if ( key == "UPARROW" ) return "fel nyíl";
		if ( key == "DOWNARROW" ) return "le nyíl";
		if ( key == "LEFTARROW" ) return "bal nyíl";
		if ( key == "RIGHTARROW" ) return "jobb nyíl";
		if ( key == "MOUSE1" ) return "bal egérgomb";
		if ( key == "MOUSE2" ) return "jobb egérgomb";
		if ( key == "MOUSE3" ) return "középső egérgomb";
		if ( key == "MOUSE4" ) return "negyedik egérgomb";
		if ( key == "MOUSE5" ) return "ötödik egérgomb";
		if ( key == "MWHEELUP" ) return "egérgörgő fel";
		if ( key == "MWHEELDOWN" ) return "egérgörgő le";
		if ( key == "LWIN" || key == "RWIN" ) return "Windows billentyű";
		if ( key == "SEMICOLON" ) return "pontosvessző";
		if ( key == "COMMA" ) return "vessző";
		if ( key == "PERIOD" ) return "pont";
		if ( key == "SLASH" ) return "perjel";
		if ( key == "BACKSLASH" ) return "fordított perjel";
		if ( key == "MINUS" ) return "kötőjel";
		if ( key == "EQUALS" ) return "egyenlőségjel";
		if ( key.size() > 6 && key.compare( 0, 6, "KP_INS" ) == 0 )
			return "numerikus nulla";
		if ( key.compare( 0, 3, "KP_" ) == 0 )
			return "numerikus " + key.substr( 3 );
		// Betűk, számok, F-billentyűk: a név maga bemondható (W, 1, F2).
		return key;
	}

	// Ismert NVDA-ütközés: az Insert az NVDA alapértelmezett
	// módosítóbillentyűje, a Caps Lock választható NVDA-billentyű.
	// Az NVDA parancsai ezekkel a módosítókkal együtt értendők, önálló
	// F-billentyűk és betűk általában átjutnak a játékhoz.
	// Üres szöveg = nincs ismert ütközés.
	inline std::string NvdaConflictHu( const std::string &rawKey )
	{
		std::string key = NormalizeKey( rawKey );
		if ( key == "INS" )
			return "Az Insert az NVDA módosítóbillentyűje. Ha játékfunkciót teszel rá, az NVDA-parancsok nem fognak működni játék közben.";
		if ( key == "CAPSLOCK" )
			return "A Caps Lock sokaknál az NVDA módosítóbillentyűje. Ha nálad is az, az NVDA-parancsok nem fognak működni játék közben.";
		if ( key == "LWIN" || key == "RWIN" )
			return "A Windows billentyű megnyomása kilép a játékból a Start menübe.";
		return "";
	}

	// Egy felhasználói kiosztás: minden művelethez egy billentyű (vagy üres).
	class Layout
	{
	public:
		Layout() { ResetDefaults(); }

		void ResetDefaults()
		{
			int n = 0;
			const ActionDef *defs = Actions( n );
			m_keys.assign( (size_t)n, "" );
			for ( int i = 0; i < n; ++i )
				m_keys[(size_t)i] = NormalizeKey( defs[i].defaultKey );
		}

		std::string KeyFor( int action ) const
		{
			if ( action < 0 || action >= (int)m_keys.size() )
				return "";
			return m_keys[(size_t)action];
		}

		// Melyik művelet használja ezt a billentyűt? -1 = egyik sem.
		int ActionForKey( const std::string &rawKey ) const
		{
			std::string key = NormalizeKey( rawKey );
			if ( key.empty() )
				return -1;
			for ( size_t i = 0; i < m_keys.size(); ++i )
				if ( m_keys[i] == key )
					return (int)i;
			return -1;
		}

		void SetKeyRaw( int action, const std::string &rawKey )
		{
			if ( action < 0 || action >= (int)m_keys.size() )
				return;
			m_keys[(size_t)action] = NormalizeKey( rawKey );
		}

		void ClearKey( int action ) { SetKeyRaw( action, "" ); }

		bool IsDefault() const
		{
			Layout def;
			return m_keys == def.m_keys;
		}

		// Profil mentése cfg formátumban: a Source motor exec-kel is
		// lefuttathatja, megosztható és biztonsági menthető.
		std::string SerializeCfg() const
		{
			int n = 0;
			const ActionDef *defs = Actions( n );
			std::string out =
				"// Half-Life 2 AccessMod - felhasznaloi billentyukiosztas\n"
				"// A bemondott billentyubeallito menu irja es tolti be indulaskor.\n"
				"// Megoszthato: masold a cfg mappaba, es importald az\n"
				"// accessmod_keys_import paranccsal, vagy futtasd exec-kel.\n";
			for ( int i = 0; i < n; ++i )
			{
				char buf[256];
				if ( m_keys[(size_t)i].empty() )
					snprintf( buf, sizeof( buf ), "// %s: nincs hozzarendelve\n",
						defs[i].command );
				else
					snprintf( buf, sizeof( buf ), "bind \"%s\" \"%s\"\n",
						m_keys[(size_t)i].c_str(), defs[i].command );
				out += buf;
			}
			return out;
		}

		// Cfg szöveg beolvasása (import). Csak ismert műveleteket vesz át;
		// az ismeretlen bind sorokat megszámolja és kihagyja.
		// Visszatér az átvett hozzárendelések számával.
		int ParseCfg( const std::string &text, int *ignoredOut = NULL )
		{
			int applied = 0, ignored = 0;
			size_t pos = 0;
			while ( pos < text.size() )
			{
				size_t eol = text.find( '\n', pos );
				std::string line = text.substr( pos,
					eol == std::string::npos ? std::string::npos : eol - pos );
				pos = ( eol == std::string::npos ) ? text.size() : eol + 1;

				std::string key, command;
				if ( !ParseBindLine( line, key, command ) )
					continue;
				int action = FindAction( command );
				if ( action < 0 )
				{
					++ignored;
					continue;
				}
				// Ha a billentyűt másik művelet használja, az elveszíti,
				// hogy a kiosztásban ne legyen duplikált billentyű.
				int other = ActionForKey( key );
				if ( other >= 0 && other != action )
					ClearKey( other );
				SetKeyRaw( action, key );
				++applied;
			}
			if ( ignoredOut )
				*ignoredOut = ignored;
			return applied;
		}

	private:
		// bind "KEY" "parancs"  vagy  bind KEY parancs
		static bool ParseBindLine( const std::string &line,
			std::string &keyOut, std::string &commandOut )
		{
			std::vector<std::string> tokens;
			size_t i = 0;
			while ( i < line.size() )
			{
				while ( i < line.size() && isspace( (unsigned char)line[i] ) )
					++i;
				if ( i >= line.size() )
					break;
				if ( line[i] == '/' && i + 1 < line.size() && line[i + 1] == '/' )
					break; // megjegyzés
				std::string tok;
				if ( line[i] == '"' )
				{
					++i;
					while ( i < line.size() && line[i] != '"' )
						tok += line[i++];
					if ( i < line.size() )
						++i;
				}
				else
				{
					while ( i < line.size() && !isspace( (unsigned char)line[i] ) )
						tok += line[i++];
				}
				if ( !tok.empty() )
					tokens.push_back( tok );
			}
			if ( tokens.size() < 3 )
				return false;
			std::string verb = tokens[0];
			for ( size_t k = 0; k < verb.size(); ++k )
				verb[k] = (char)tolower( (unsigned char)verb[k] );
			if ( verb != "bind" )
				return false;
			keyOut = NormalizeKey( tokens[1] );
			// A parancs több szóból is állhat (impulse 100, save quick).
			commandOut = tokens[2];
			for ( size_t t = 3; t < tokens.size(); ++t )
				commandOut += " " + tokens[t];
			return !keyOut.empty() && !commandOut.empty();
		}

		std::vector<std::string> m_keys;
	};

	// Egy átbillentyűzés menete: várakozás -> (NVDA-figyelmeztetés) ->
	// (ütközés) -> kész / mégse. A Layout csak a véglegesítéskor változik.
	class RebindSession
	{
	public:
		enum State
		{
			STATE_IDLE = 0,
			STATE_WAITING_KEY, // „Nyomd meg az új billentyűt"
			STATE_NVDA_WARN,   // NVDA-ütközés: folytatás vagy mégse
			STATE_CONFLICT,    // ütközés: csere / felülírás / mégse
			STATE_DONE,
			STATE_CANCELED,
		};

		enum ConflictChoice
		{
			CHOICE_SWAP = 0,     // a két művelet billentyűt cserél
			CHOICE_OVERWRITE,    // a másik művelet elveszíti a billentyűt
			CHOICE_CANCEL,
		};

		RebindSession()
			: m_layout( NULL ), m_action( -1 ), m_other( -1 ),
			  m_state( STATE_IDLE ) {}

		State GetState() const { return m_state; }
		int Action() const { return m_action; }
		int OtherAction() const { return m_other; }
		std::string PendingKey() const { return m_pendingKey; }

		// Indítás; a visszatérő szöveg bemondandó.
		std::string Begin( Layout *layout, int action )
		{
			m_layout = layout;
			m_action = action;
			m_other = -1;
			m_pendingKey.clear();
			if ( !layout || action < 0 || action >= ActionCount() )
			{
				m_state = STATE_CANCELED;
				return "Ismeretlen művelet, a billentyűbeállítás megszakadt.";
			}
			m_state = STATE_WAITING_KEY;
			int n = 0;
			const ActionDef *defs = Actions( n );
			std::string cur = layout->KeyFor( action );
			std::string text = std::string( defs[action].nameHu ) + ". ";
			text += cur.empty()
				? "Jelenleg nincs billentyű hozzárendelve. "
				: "Jelenlegi billentyű: " + KeyNameHu( cur ) + " billentyű. ";
			text += "Nyomd meg az új billentyűt, vagy az Escape billentyűt a megszakításhoz.";
			return text;
		}

		// Rögzített billentyűleütés feldolgozása; bemondandó szöveg.
		std::string FeedKey( const std::string &rawKey )
		{
			if ( m_state != STATE_WAITING_KEY )
				return "";
			std::string key = NormalizeKey( rawKey );
			if ( key.empty() || key == "ESC" )
			{
				m_state = STATE_CANCELED;
				return "Billentyűbeállítás megszakítva, a kiosztás nem változott.";
			}
			m_pendingKey = key;
			std::string warn = NvdaConflictHu( key );
			if ( !warn.empty() )
			{
				m_state = STATE_NVDA_WARN;
				return "Figyelem: " + warn +
					" Biztosan a " + KeyNameHu( key ) +
					" billentyűt szeretnéd használni?";
			}
			return ContinueAfterNvdaCheck();
		}

		// NVDA-figyelmeztetés utáni döntés.
		std::string ConfirmNvda( bool proceed )
		{
			if ( m_state != STATE_NVDA_WARN )
				return "";
			if ( !proceed )
			{
				m_state = STATE_CANCELED;
				return "Billentyűbeállítás megszakítva, a kiosztás nem változott.";
			}
			return ContinueAfterNvdaCheck();
		}

		// Ütközés utáni döntés: csere / felülírás / mégse.
		std::string ResolveConflict( ConflictChoice choice )
		{
			if ( m_state != STATE_CONFLICT )
				return "";
			int n = 0;
			const ActionDef *defs = Actions( n );
			if ( choice == CHOICE_CANCEL )
			{
				m_state = STATE_CANCELED;
				return "Billentyűbeállítás megszakítva, a kiosztás nem változott.";
			}
			std::string oldKey = m_layout->KeyFor( m_action );
			if ( choice == CHOICE_SWAP )
			{
				m_layout->SetKeyRaw( m_other, oldKey );
				m_layout->SetKeyRaw( m_action, m_pendingKey );
				m_state = STATE_DONE;
				return std::string( "Csere kész. " ) + defs[m_action].nameHu +
					": " + KeyNameHu( m_pendingKey ) + " billentyű. " +
					defs[m_other].nameHu + ": " +
					( oldKey.empty() ? std::string( "nincs hozzárendelve." )
						: KeyNameHu( oldKey ) + " billentyű." );
			}
			// Felülírás: a másik művelet billentyű nélkül marad.
			m_layout->ClearKey( m_other );
			m_layout->SetKeyRaw( m_action, m_pendingKey );
			m_state = STATE_DONE;
			return std::string( "Kész. " ) + defs[m_action].nameHu + ": " +
				KeyNameHu( m_pendingKey ) + " billentyű. " +
				defs[m_other].nameHu + " mostantól nincs billentyűhöz rendelve.";
		}

	private:
		std::string ContinueAfterNvdaCheck()
		{
			int n = 0;
			const ActionDef *defs = Actions( n );
			if ( m_layout->KeyFor( m_action ) == m_pendingKey )
			{
				m_state = STATE_DONE;
				return std::string( defs[m_action].nameHu ) +
					" már a " + KeyNameHu( m_pendingKey ) +
					" billentyűn van, nem változott semmi.";
			}
			m_other = m_layout->ActionForKey( m_pendingKey );
			if ( m_other >= 0 )
			{
				m_state = STATE_CONFLICT;
				return "Ütközés: a " + KeyNameHu( m_pendingKey ) +
					" billentyűt jelenleg a következő művelet használja: " +
					defs[m_other].nameHu +
					". Válaszd ki, mi történjen: csere, felülírás vagy mégse.";
			}
			m_layout->SetKeyRaw( m_action, m_pendingKey );
			m_state = STATE_DONE;
			return std::string( "Kész. " ) + defs[m_action].nameHu + ": " +
				KeyNameHu( m_pendingKey ) + " billentyű.";
		}

		Layout *m_layout;
		int m_action;
		int m_other;
		std::string m_pendingKey;
		State m_state;
	};
}
