
#include <time.h>

#include "eclipse.h"
#include "soundgarden.h"

#include "app/app.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"

#include "mainmenu/mainmenu.h"
#include "mainmenu/disavowed_interface.h"

#include "options/options.h"

#include "reimagined/localization/localization.h"   // ReImagined: A3
#include "reimagined/saveslots/profile.h"             // ReImagined: A3

#include "mmgr.h"



DisavowedInterface::DisavowedInterface ()
{
}

DisavowedInterface::~DisavowedInterface ()
{
}

void DisavowedInterface::ReturnToMainMenuClick ( Button *button )
{

	app->GetMainMenu ()->RunScreen ( MAINMENU_LOGIN );

}

void DisavowedInterface::Create ()
{

	if ( !IsVisible () ) {

//		SgStopMod ();

		EclRegisterButton ( 120, 130, 450, 200, " ", "", "disavowed" );
		EclRegisterButtonCallbacks ( "disavowed", textbutton_draw, NULL, NULL, NULL );

		starttime = time(NULL);

	}


}

void DisavowedInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "disavowed" );
		EclRemoveButton ( "disavowed_mainmenu" );

	}

}

void DisavowedInterface::Update ()
{

	if ( IsVisible () ) {

		if ( starttime != -1 && time(NULL) > starttime + 4 ) {

			if ( strcmp ( EclGetButton ( "disavowed" )->caption, " " ) == 0 ) {

				// ReImagined: A3. In normal mode the agent is not lost: the last save is still on file.
				static char ri_disavowed_text [1024];
				UplinkSnprintf ( ri_disavowed_text, sizeof ( ri_disavowed_text ), "%s%s", 
					"We have recently been informed by a large corporation that you have \n"
													 	"been caught hacking into one of their primary computer systems.\n\n"
														"As such, we have been forced to disavow all knowledge of your actions \n"
														"and strike you off the active agents list.\n\n"
														"Your gateway and accounts have already been siezed.\n\n"
														"Let this be a warning to be more careful next time.",
					RiLastDeathWasSoft () ? UT("reimagined.a3.disavowed_soft", "\n\nYour last saved file is still on record. Log in again to resume from it.") : "" );
				EclRegisterCaptionChange ( "disavowed", ri_disavowed_text );
				starttime = time(NULL);				

			}
			else {

				// Exit button

				int screenw = app->GetOptions ()->GetOptionValue ("graphics_screenwidth");
				int screenh = app->GetOptions ()->GetOptionValue ("graphics_screenheight");

				EclRegisterButton ( screenw - 40, screenh - 40, 32, 32, "", UT("mainmenu.disavowed.return_to_main_menu_tip", "Return to Main Menu"), "disavowed_mainmenu" );		// ReImagined (D1-bulk)
				EclRegisterButtonCallback ( "disavowed_mainmenu", ReturnToMainMenuClick );
				button_assignbitmaps ( "disavowed_mainmenu", "mainmenu/exitgame.tif", "mainmenu/exitgame_h.tif", "mainmenu/exitgame_c.tif" );

				starttime = -1;

			}

		}

	}

}

bool DisavowedInterface::IsVisible ()
{

	return ( EclGetButton ( "disavowed" ) != NULL );

}


int  DisavowedInterface::ScreenID ()
{
	return MAINMENU_DISAVOWED;
}
