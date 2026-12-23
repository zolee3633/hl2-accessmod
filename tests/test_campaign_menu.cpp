// Kampányfelismerés és bemondott menü egységtesztje (motorfüggetlen).
// Futtatás: g++ -std=c++11 -I src/accessmod/shared tests/test_campaign_menu.cpp -o /tmp/test_campaign_menu && /tmp/test_campaign_menu
#include <cassert>
#include <cstdio>
#include <cstring>
#include "campaign.h"
#include "spoken_menu.h"

using namespace AccessModCampaign;
using namespace AccessModMenu;

int main()
{
	// Kampányfelismerés pályanév-előtag alapján.
	assert( Detect( "d1_trainstation_01" ) == CAMPAIGN_HL2 );
	assert( Detect( "d2_coast_01" ) == CAMPAIGN_HL2 );
	assert( Detect( "d3_c17_01" ) == CAMPAIGN_HL2 );
	assert( Detect( "ep1_citadel_00" ) == CAMPAIGN_EP1 );
	assert( Detect( "ep1_c17_05" ) == CAMPAIGN_EP1 );
	assert( Detect( "ep2_outland_01" ) == CAMPAIGN_EP2 );
	assert( Detect( "EP2_OUTLAND_12A" ) == CAMPAIGN_EP2 );
	assert( Detect( "maps/ep1_citadel_00.bsp" ) == CAMPAIGN_EP1 );
	assert( Detect( "background01" ) == CAMPAIGN_UNKNOWN );
	assert( Detect( NULL ) == CAMPAIGN_UNKNOWN );
	assert( Detect( "" ) == CAMPAIGN_UNKNOWN );

	// Mappák és első pályák.
	assert( !strcmp( Folder( CAMPAIGN_HL2 ), "hl2" ) );
	assert( !strcmp( Folder( CAMPAIGN_EP1 ), "ep1" ) );
	assert( !strcmp( Folder( CAMPAIGN_EP2 ), "ep2" ) );
	assert( !strcmp( FirstMap( CAMPAIGN_HL2 ), "d1_trainstation_01" ) );
	assert( !strcmp( FirstMap( CAMPAIGN_EP1 ), "ep1_citadel_00" ) );
	assert( !strcmp( FirstMap( CAMPAIGN_EP2 ), "ep2_outland_01" ) );

	// Fejezetlisták: minden fejezet kezdőpályája a saját kampányához tartozik.
	const Campaign all[] = { CAMPAIGN_HL2, CAMPAIGN_EP1, CAMPAIGN_EP2 };
	for ( int i = 0; i < 3; ++i )
	{
		int n = 0;
		const Chapter *ch = Chapters( all[i], n );
		assert( n > 0 );
		for ( int j = 0; j < n; ++j )
			assert( Detect( ch[j].startMap ) == all[i] );
		assert( !strcmp( ch[0].startMap, FirstMap( all[i] ) ) );
	}

	// Menü: főmenü -> játékválasztás -> Episode One -> új játék.
	Menu menu;
	menu.Open();
	assert( menu.IsOpen() && menu.GetLevel() == LEVEL_MAIN );
	assert( menu.ItemLabel( 1 ) == "Játékválasztás" );
	menu.Move( 1 );
	Action a = menu.Select();
	assert( a.type == ACTION_NONE && menu.GetLevel() == LEVEL_CAMPAIGN_SELECT );
	menu.Move( 1 ); // Episode One
	assert( menu.ItemLabel( 1 ).find( "Episode One" ) != std::string::npos );
	a = menu.Select();
	assert( menu.GetLevel() == LEVEL_CAMPAIGN && menu.GetCampaign() == CAMPAIGN_EP1 );
	a = menu.Select(); // Új játék
	assert( a.type == ACTION_NEW_GAME && a.map == "ep1_citadel_00" );
	assert( !menu.IsOpen() );

	// Menü: HL2 fejezetválasztás, körbejárás és vissza.
	menu.Open();
	menu.Move( 1 );
	menu.Select();          // játékválasztás (az előző kampányon áll)
	menu.Move( -1 );        // Half-Life 2
	menu.Select();
	menu.Move( 1 );
	menu.Select();          // fejezetválasztás
	assert( menu.GetLevel() == LEVEL_CHAPTERS );
	assert( menu.ItemCount() == 15 ); // 14 fejezet + Vissza
	menu.Move( -1 );        // körbe: utolsó elem = Vissza
	assert( menu.ItemLabel( menu.ItemCount() - 1 ) == "Vissza" );
	a = menu.Select();
	assert( a.type == ACTION_NONE && menu.GetLevel() == LEVEL_CAMPAIGN );
	menu.Back();
	assert( menu.GetLevel() == LEVEL_CAMPAIGN_SELECT );
	menu.Back();
	assert( menu.GetLevel() == LEVEL_MAIN );
	menu.Back();
	assert( !menu.IsOpen() );

	// Menü: Episode Two fejezet indítása.
	menu.Open();
	menu.Move( 1 );
	menu.Select();
	menu.Move( 2 );
	menu.Select();          // Episode Two
	menu.Move( 1 );
	menu.Select();          // fejezetek
	menu.Move( 6 );         // 7. fejezet
	a = menu.Select();
	assert( a.type == ACTION_CHAPTER && a.campaign == CAMPAIGN_EP2 );
	assert( Detect( a.map.c_str() ) == CAMPAIGN_EP2 );

	// Menü: beállítás kapcsoló és kilépés.
	menu.Open();
	menu.Move( 2 );
	menu.Select();
	assert( menu.GetLevel() == LEVEL_SETTINGS );
	a = menu.Select();
	assert( a.type == ACTION_SETTING && a.setting == "speech" );
	menu.Back();
	menu.Move( 1 );         // Beállításokról Kilépésre
	a = menu.Select();
	assert( a.type == ACTION_QUIT );

	// Bemondásszöveg tartalmazza a címet és a pozíciót.
	menu.Open();
	assert( menu.AnnounceText().find( "1/4" ) != std::string::npos );

	// Teszt-ugrás a következő pályára.
	assert( AccessModCampaign::NextTestMap( "d1_trainstation_01" ) ==
		"d1_trainstation_02" );
	assert( AccessModCampaign::NextTestMap( "d1_trainstation_05" ) ==
		"d1_canals_01" );
	assert( AccessModCampaign::NextTestMap( "ep1_citadel_00" ) == "ep1_citadel_01" );
	assert( AccessModCampaign::NextTestMap( "ep1_citadel_02" ) == "ep1_citadel_02b" );
	assert( AccessModCampaign::NextTestMap( "ep1_citadel_04" ) == "ep1_c17_00" );
	assert( AccessModCampaign::NextTestMap( "ep2_outland_12" ).empty() );

	printf( "test_campaign_menu: OK\n" );
	return 0;
}
