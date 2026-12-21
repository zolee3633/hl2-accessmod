// Bemondott saját menü állapotgépe (motorfüggetlen, egységtesztelhető).
//
// Az egyesített Steam-kiadás főmenüje egy játékból kínálja a Half-Life 2,
// Episode One és Episode Two kampányt; a saját menünk ugyanezt a szerkezetet
// követi bemondással:
//   Főmenü: Folytatás / Játékválasztás / Beállítások / Kilépés
//   Játékválasztás: Half-Life 2 / Episode One / Episode Two / Vissza
//   Kampány: Új játék / Fejezetválasztás / Folytatás / Vissza
//   Fejezetválasztás: a kampány fejezetei + Vissza
//   Beállítások: kapcsolók + Billentyűbeállítások + Vissza
//   Billentyűbeállítások: műveletek magyar névvel és aktuális
//     billentyűvel, alapértelmezett kiosztás visszaállítása, Vissza.
//     Művelet kiválasztása után a kliens rögzíti a következő
//     billentyűleütést („Nyomd meg az új billentyűt"); ütközésnél és
//     NVDA-figyelmeztetésnél külön döntési szint nyílik (csere /
//     felülírás / mégse, illetve folytatás / mégse).
//
// A Select() egy Action-t ad vissza; a végrehajtás (map/load/quit/convar)
// a kliens dolga, így ez a fejléc SDK nélkül is tesztelhető.
#pragma once
#include <cstdio>
#include <string>
#include "campaign.h"
#include "key_bindings.h"
#include "version.h"

namespace AccessModMenu
{
	enum Level
	{
		LEVEL_MAIN = 0,
		LEVEL_CAMPAIGN_SELECT,
		LEVEL_CAMPAIGN,
		LEVEL_CHAPTERS,
		LEVEL_SETTINGS,
		LEVEL_KEYS,              // billentyűbeállítás: műveletek listája
		LEVEL_KEYS_CONFIRM_RESET,// alapértelmezett kiosztás megerősítése
		LEVEL_KEYS_CONFLICT,     // ütközés: csere / felülírás / mégse
		LEVEL_KEYS_NVDA_WARN,    // NVDA-ütközés: folytatás / mégse
	};

	enum ActionType
	{
		ACTION_NONE = 0,     // csak menün belül mozogtunk, bemondás kell
		ACTION_CONTINUE,     // mentés folytatása (load quick)
		ACTION_NEW_GAME,     // map = a kampány első pályája
		ACTION_CHAPTER,      // map = a fejezet kezdőpályája
		ACTION_SETTING,      // setting = kapcsoló azonosítója
		ACTION_KEY_REBIND,   // setting = művelet parancsa; a kliens rögzít
		ACTION_KEYS_RESET,   // alapértelmezett kiosztás visszaállítása
		ACTION_KEYS_CONFLICT_CHOICE, // setting = swap / overwrite / cancel
		ACTION_KEYS_NVDA_CHOICE,     // setting = confirm / cancel
		ACTION_QUIT,
		ACTION_TEST_NEXT_MAP, // teszt: ugrás a következő pályára
	};

	struct Action
	{
		ActionType type;
		AccessModCampaign::Campaign campaign;
		std::string map;
		std::string setting;
		Action() : type( ACTION_NONE ), campaign( AccessModCampaign::CAMPAIGN_UNKNOWN ) {}
	};

	class Menu
	{
	public:
		Menu() : m_level( LEVEL_MAIN ), m_index( 0 ),
			m_campaign( AccessModCampaign::CAMPAIGN_HL2 ), m_open( false ),
			m_keys( NULL ), m_autoMission( false ) {}

		// A billentyűlista az aktuális kiosztást mutatja; a kliens adja át.
		void SetKeyLayout( const AccessModKeys::Layout *keys ) { m_keys = keys; }

		// Automission állapota a beállítások címkéjéhez (0.9.6).
		// Alapból kikapcsolva: a kézi mód az alapértelmezett.
		void SetAutoMission( bool on ) { m_autoMission = on; }
		bool AutoMission() const { return m_autoMission; }

		bool IsOpen() const { return m_open; }
		Level GetLevel() const { return m_level; }
		AccessModCampaign::Campaign GetCampaign() const { return m_campaign; }

		void Open()
		{
			m_open = true;
			m_level = LEVEL_MAIN;
			m_index = 0;
		}

		void Close() { m_open = false; }

		// Közvetlen nyitás a billentyűbeállításra (accessmod_keys parancs).
		void OpenKeys()
		{
			m_open = true;
			m_level = LEVEL_KEYS;
			m_index = 0;
		}

		// Döntési szintek megnyitása a kliens felől, ütközés/figyelmeztetés
		// esetén. A bemondott szöveget a kliens adja (a RebindSession
		// üzenete), a menü csak a választási lehetőségeket sorolja.
		void OpenKeysConflict() { m_open = true; m_level = LEVEL_KEYS_CONFLICT; m_index = 0; }
		void OpenKeysNvdaWarn() { m_open = true; m_level = LEVEL_KEYS_NVDA_WARN; m_index = 0; }
		void ReturnToKeys( int index )
		{
			m_open = true;
			m_level = LEVEL_KEYS;
			m_index = index;
			if ( m_index < 0 || m_index >= ItemCount() )
				m_index = 0;
		}
		bool IsKeysChoiceLevel() const
		{
			return m_level == LEVEL_KEYS_CONFLICT || m_level == LEVEL_KEYS_NVDA_WARN;
		}

		int ItemCount() const
		{
			switch ( m_level )
			{
			case LEVEL_MAIN: return 4;             // Folytatás, Játékválasztás, Beállítások, Kilépés
			case LEVEL_CAMPAIGN_SELECT: return 4;  // HL2, EP1, EP2, Vissza
			case LEVEL_CAMPAIGN: return 5;         // Új játék, Fejezetek, Folytatás, Teszt-ugrás, Vissza
			case LEVEL_CHAPTERS:
			{
				int n = 0;
				AccessModCampaign::Chapters( m_campaign, n );
				return n + 1; // + Vissza
			}
			case LEVEL_SETTINGS: return 8;         // 5 kapcsoló + billentyűk + verzió/frissítés + Vissza
			case LEVEL_KEYS:
				// műveletek + alapértelmezett visszaállítása + Vissza
				return AccessModKeys::ActionCount() + 2;
			case LEVEL_KEYS_CONFIRM_RESET: return 2; // Igen / Mégse
			case LEVEL_KEYS_CONFLICT: return 3;      // Csere / Felülírás / Mégse
			case LEVEL_KEYS_NVDA_WARN: return 2;     // Folytatás / Mégse
			}
			return 0;
		}

		std::string Title() const
		{
			switch ( m_level )
			{
			case LEVEL_MAIN: return std::string( "AccessMod főmenü, " ) + AccessModVersion::Current() + " verzió";
			case LEVEL_CAMPAIGN_SELECT: return "Játékválasztás";
			case LEVEL_CAMPAIGN: return AccessModCampaign::NameHu( m_campaign );
			case LEVEL_CHAPTERS:
				return std::string( "Fejezetválasztás: " ) + AccessModCampaign::NameHu( m_campaign );
			case LEVEL_SETTINGS: return "Akadálymentesítési beállítások";
			case LEVEL_KEYS: return "Billentyűbeállítások";
			case LEVEL_KEYS_CONFIRM_RESET: return "Alapértelmezett kiosztás visszaállítása";
			case LEVEL_KEYS_CONFLICT: return "Billentyűütközés";
			case LEVEL_KEYS_NVDA_WARN: return "NVDA-figyelmeztetés";
			}
			return "";
		}

		std::string ItemLabel( int index ) const
		{
			if ( index < 0 || index >= ItemCount() )
				return "";
			switch ( m_level )
			{
			case LEVEL_MAIN:
				switch ( index )
				{
				case 0: return "Folytatás";
				case 1: return "Játékválasztás";
				case 2: return "Beállítások";
				case 3: return "Kilépés";
				}
				break;
			case LEVEL_CAMPAIGN_SELECT:
				switch ( index )
				{
				case 0: return "Half-Life 2";
				case 1: return "Half-Life 2: Episode One";
				case 2: return "Half-Life 2: Episode Two";
				case 3: return "Vissza";
				}
				break;
			case LEVEL_CAMPAIGN:
				switch ( index )
				{
				case 0: return std::string( "Új játék: " ) + AccessModCampaign::NameHu( m_campaign );
				case 1: return "Fejezetválasztás";
				case 2: return "Folytatás";
				case 3: return "Teszt: ugrás a következő pályára";
				case 4: return "Vissza";
				}
				break;
			case LEVEL_CHAPTERS:
			{
				int n = 0;
				const AccessModCampaign::Chapter *ch = AccessModCampaign::Chapters( m_campaign, n );
				if ( index < n )
					return ch[index].titleHu;
				return "Vissza";
			}
			case LEVEL_SETTINGS:
				switch ( index )
				{
				case 0: return "Beszéd ki vagy be";
				case 1: return "Alacsony életerő figyelmeztetése ki vagy be";
				case 2: return "Harcsegítség foka";
				case 3: return "Automatikus tüzelés ki vagy be";
				case 4: return m_autoMission
					? "Automission mód: bekapcsolva"
					: "Automission mód: kikapcsolva";
				case 5: return "Billentyűbeállítások";
				case 6: return "Verzió és frissítés ellenőrzése";
				case 7: return "Vissza";
				}
				break;
			case LEVEL_KEYS:
			{
				int n = 0;
				const AccessModKeys::ActionDef *defs = AccessModKeys::Actions( n );
				if ( index < n )
				{
					std::string key = m_keys ? m_keys->KeyFor( index )
						: std::string( defs[index].defaultKey );
					std::string label = std::string( defs[index].nameHu ) + ": ";
					label += key.empty() ? "nincs hozzárendelve"
						: AccessModKeys::KeyNameHu( key ) + " billentyű";
					return label;
				}
				if ( index == n )
					return "Alapértelmezett kiosztás visszaállítása";
				return "Vissza";
			}
			case LEVEL_KEYS_CONFIRM_RESET:
				return index == 0
					? "Igen, állítsd vissza az alapértelmezett kiosztást"
					: "Mégse";
			case LEVEL_KEYS_CONFLICT:
				switch ( index )
				{
				case 0: return "Csere: a két művelet billentyűt cserél";
				case 1: return "Felülírás: a másik művelet elveszíti a billentyűt";
				case 2: return "Mégse";
				}
				break;
			case LEVEL_KEYS_NVDA_WARN:
				return index == 0
					? "Folytatás: mégis ezt a billentyűt használom"
					: "Mégse";
			}
			return "";
		}

		// Aktuális elem bemondandó szövege: "Cím. 2/4: Játékválasztás"
		std::string AnnounceText() const
		{
			char buf[64];
			snprintf( buf, sizeof( buf ), "%d/%d: ", m_index + 1, ItemCount() );
			return Title() + ". " + buf + ItemLabel( m_index );
		}

		void Move( int delta )
		{
			int n = ItemCount();
			if ( n <= 0 )
				return;
			m_index = ( ( m_index + delta ) % n + n ) % n;
		}

		// Vissza egy szintet; főmenüben bezárja a menüt.
		void Back()
		{
			switch ( m_level )
			{
			case LEVEL_MAIN: m_open = false; break;
			case LEVEL_CAMPAIGN_SELECT: m_level = LEVEL_MAIN; m_index = 1; break;
			case LEVEL_CAMPAIGN: m_level = LEVEL_CAMPAIGN_SELECT; m_index = CampaignIndex(); break;
			case LEVEL_CHAPTERS: m_level = LEVEL_CAMPAIGN; m_index = 1; break;
			case LEVEL_SETTINGS: m_level = LEVEL_MAIN; m_index = 2; break;
			case LEVEL_KEYS: m_level = LEVEL_SETTINGS; m_index = 5; break;
			case LEVEL_KEYS_CONFIRM_RESET:
				m_level = LEVEL_KEYS;
				m_index = AccessModKeys::ActionCount(); // a visszaállítás pontja
				break;
			case LEVEL_KEYS_CONFLICT:
			case LEVEL_KEYS_NVDA_WARN:
				// A Vissza itt „mégse" döntés; a kliens kezeli, mielőtt
				// Back()-et hívna (IsKeysChoiceLevel). Ide csak védelemből
				// jutunk: vissza a billentyűlistára.
				m_level = LEVEL_KEYS; m_index = 0; break;
			}
		}

		Action Select()
		{
			Action a;
			a.campaign = m_campaign;
			switch ( m_level )
			{
			case LEVEL_MAIN:
				if ( m_index == 0 ) { a.type = ACTION_CONTINUE; m_open = false; }
				else if ( m_index == 1 ) { m_level = LEVEL_CAMPAIGN_SELECT; m_index = CampaignIndex(); }
				else if ( m_index == 2 ) { m_level = LEVEL_SETTINGS; m_index = 0; }
				else if ( m_index == 3 ) { a.type = ACTION_QUIT; m_open = false; }
				break;
			case LEVEL_CAMPAIGN_SELECT:
				if ( m_index == 3 ) { Back(); }
				else
				{
					m_campaign = (AccessModCampaign::Campaign)( AccessModCampaign::CAMPAIGN_HL2 + m_index );
					a.campaign = m_campaign;
					m_level = LEVEL_CAMPAIGN;
					m_index = 0;
				}
				break;
			case LEVEL_CAMPAIGN:
				if ( m_index == 0 )
				{
					a.type = ACTION_NEW_GAME;
					a.map = AccessModCampaign::FirstMap( m_campaign );
					m_open = false;
				}
				else if ( m_index == 1 ) { m_level = LEVEL_CHAPTERS; m_index = 0; }
				else if ( m_index == 2 ) { a.type = ACTION_CONTINUE; m_open = false; }
				else if ( m_index == 3 ) { a.type = ACTION_TEST_NEXT_MAP; m_open = false; }
				else { Back(); }
				break;
			case LEVEL_CHAPTERS:
			{
				int n = 0;
				const AccessModCampaign::Chapter *ch = AccessModCampaign::Chapters( m_campaign, n );
				if ( m_index < n )
				{
					a.type = ACTION_CHAPTER;
					a.map = ch[m_index].startMap;
					m_open = false;
				}
				else
				{
					Back();
				}
				break;
			}
			case LEVEL_SETTINGS:
				if ( m_index == 7 ) { Back(); }
				else if ( m_index == 5 ) { m_level = LEVEL_KEYS; m_index = 0; }
				else if ( m_index == 4 )
				{
					a.type = ACTION_SETTING;
					a.setting = "automission";
				}
				else if ( m_index == 6 )
				{
					a.type = ACTION_SETTING;
					a.setting = "version";
				}
				else
				{
					a.type = ACTION_SETTING;
					switch ( m_index )
					{
					case 0: a.setting = "speech"; break;
					case 1: a.setting = "health_warnings"; break;
					case 2: a.setting = "combat_assist"; break;
					case 3: a.setting = "auto_fire"; break;
					}
				}
				break;
			case LEVEL_KEYS:
			{
				int n = 0;
				const AccessModKeys::ActionDef *defs = AccessModKeys::Actions( n );
				if ( m_index < n )
				{
					// A menü nyitva marad; a kliens rögzíti a következő
					// billentyűleütést, majd ide tér vissza.
					a.type = ACTION_KEY_REBIND;
					a.setting = defs[m_index].command;
				}
				else if ( m_index == n )
				{
					m_level = LEVEL_KEYS_CONFIRM_RESET;
					m_index = 1; // alapból a „Mégse" álljon, véletlen ellen
				}
				else
				{
					Back();
				}
				break;
			}
			case LEVEL_KEYS_CONFIRM_RESET:
				if ( m_index == 0 )
				{
					a.type = ACTION_KEYS_RESET;
					m_level = LEVEL_KEYS;
					m_index = AccessModKeys::ActionCount();
				}
				else
				{
					Back();
				}
				break;
			case LEVEL_KEYS_CONFLICT:
				a.type = ACTION_KEYS_CONFLICT_CHOICE;
				a.setting = m_index == 0 ? "swap"
					: ( m_index == 1 ? "overwrite" : "cancel" );
				break;
			case LEVEL_KEYS_NVDA_WARN:
				a.type = ACTION_KEYS_NVDA_CHOICE;
				a.setting = m_index == 0 ? "confirm" : "cancel";
				break;
			}
			return a;
		}

	private:
		int CampaignIndex() const
		{
			int i = (int)m_campaign - (int)AccessModCampaign::CAMPAIGN_HL2;
			return ( i < 0 || i > 2 ) ? 0 : i;
		}

		Level m_level;
		int m_index;
		AccessModCampaign::Campaign m_campaign;
		bool m_open;
		const AccessModKeys::Layout *m_keys;
		bool m_autoMission;
	};
}
