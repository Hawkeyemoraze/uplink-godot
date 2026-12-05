// -*- tab-width:4 c-file-style:"cc-mode" -*-
#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>

#include <GL/glu.h>

#include "soundgarden.h"
#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "options/options.h"

#include "mainmenu/mainmenu.h"
#include "mainmenu/theme_interface.h"

#include "reimagined/localization/localization.h"	// ReImagined (D1-bulk)
#include "gucci.h"
#include "reimagined/ui/themedraw.h"     // ReImagined (GW-7): glass panels
#include "reimagined/ui/themestyle.h"
#include "reimagined/ui/menumotion.h"		// ReImagined: options screens appear in place
#include "mmgr.h"

void Init_Fonts ();                                     // ReImagined (GW-2): uplink.cpp, reloads theme fonts

DArray <char *> *ThemeInterface::themes = NULL;
int ThemeInterface::currentSelect = -1;


void ThemeInterface::ReturnToMainMenuClick ( Button *button )
{

	app->GetMainMenu ()->RunScreen ( MAINMENU_OPTIONS );

}

void ThemeInterface::ApplyClick ( Button *button )
{

    DArray <char *> *themes = ListAvailableThemes ();
    if ( themes->ValidIndex (currentSelect) ) {
        char *newThemeName = themes->GetData( currentSelect );
        app->GetOptions ()->SetThemeName ( newThemeName );   
    }
    GciDeleteAllTrueTypeFonts ();                       // ReImagined (GW-2): the theme may bring its own fonts
    Init_Fonts ();

    EclReset ( app->GetOptions ()->GetOptionValue( "graphics_screenwidth" ),
               app->GetOptions ()->GetOptionValue( "graphics_screenheight" ) );

    app->GetMainMenu ()->RunScreen ( MAINMENU_THEME );

}

void ThemeInterface::DefaultClick ( Button *button )
{

    app->GetOptions ()->SetThemeName ( "graphics" );
    GciDeleteAllTrueTypeFonts ();                       // ReImagined (GW-2)
    Init_Fonts ();

    EclReset ( app->GetOptions ()->GetOptionValue( "graphics_screenwidth" ),
               app->GetOptions ()->GetOptionValue( "graphics_screenheight" ) );
    
    app->GetMainMenu ()->RunScreen ( MAINMENU_THEME );
    currentSelect = -1;

}

ThemeInterface::ThemeInterface ()
{
}

ThemeInterface::~ThemeInterface ()
{
}

DArray <char *> *ThemeInterface::ListAvailableThemes ()
{

    if ( !themes ) {

        themes = ListSubdirs ( app->path );

		for ( int i = themes->Size() - 1; i >= 0; --i ) {
			if ( themes->ValidIndex (i) ) {

				// Is there a theme in here?

				char themeFilename[256];
				UplinkSnprintf ( themeFilename, sizeof ( themeFilename ), "%s/theme.txt", themes->GetData(i) );
				
                if ( !RsArchiveFileLoaded (themeFilename) ) {
					delete [] themes->GetData (i);
					themes->RemoveData (i);
					continue;
				}

                char *lowercaseThemename = LowerCaseString( themes->GetData(i) );
				if ( strcmp ( lowercaseThemename, "graphics" ) == 0 ) {
					delete [] themes->GetData (i);
                    themes->RemoveData (i);
				}
                delete [] lowercaseThemename;

			}
		}

		return themes;

    }
    else
        return themes;

}

void ThemeInterface::ThemeNameDraw ( Button *button, bool highlighted, bool clicked )
{

    UplinkAssert (button);

    char unused [64];
    int index;
    sscanf ( button->name, "%s %d", unused, &index );
    
    if ( highlighted || clicked || index == currentSelect ) {

	    glBegin ( GL_QUADS );		
		    SetColour ( "PanelHighlightA" );	glVertex2i ( button->x, button->y + button->height );
		    SetColour ( "PanelHighlightB" );	glVertex2i ( button->x, button->y );
		    SetColour ( "PanelHighlightA" );	glVertex2i ( button->x + button->width, button->y );
		    SetColour ( "PanelHighlightB" );	glVertex2i ( button->x + button->width, button->y + button->height );
	    glEnd ();

    }
    else {

	    if ( !RiGlassPanelBox ( button->x, button->y, button->width, button->height ) ) {   // ReImagined (GW-7)

	    glBegin ( GL_QUADS );		
		    SetColour ( "PanelBackgroundA" );   glVertex2i ( button->x, button->y + button->height );
		    SetColour ( "PanelBackgroundB" );   glVertex2i ( button->x, button->y );
		    SetColour ( "PanelBackgroundA" );   glVertex2i ( button->x + button->width, button->y );
		    SetColour ( "PanelBackgroundB" );   glVertex2i ( button->x + button->width, button->y + button->height );
	    glEnd ();

	    }

    }

    if ( clicked || index == currentSelect ) {

        SetColour ( "PanelHighlightBorder" );
        border_draw ( button );

    }
    else {

	    SetColour ( "PanelBorder" );
	    if ( !RiThemeGlassButtons () ) border_draw ( button );   // ReImagined (GW-7)

    }

	int xpos = (button->x + button->width  / 2) - ( GciTextWidth ( button->caption ) / 2 );
	int ypos = (button->y + button->height / 2) + 2;

    SetColour ( "DefaultText" );
    GciDrawText ( xpos, ypos, button->caption );

}

void ThemeInterface::ThemeNameClick ( Button *button )
{

    UplinkAssert (button);

    char unused [64];
    int index;
    sscanf ( button->name, "%s %d", unused, &index );
  
    currentSelect = index;

    DArray <char *> *themes = ListAvailableThemes ();
    for ( int i = 0; i < themes->Size(); ++i ) {
        if ( themes->ValidIndex (i) ) {

            char bname [64];
            UplinkSnprintf ( bname, sizeof ( bname ), "theme %d", i );
            EclDirtyButton ( bname );

        }
    }

}

void ThemeInterface::Create ()
{
	
	if ( !IsVisible () ) {

		MainMenuScreen::Create ();

		int screenw = app->GetOptions ()->GetOptionValue ("graphics_screenwidth");
		int screenh = app->GetOptions ()->GetOptionValue ("graphics_screenheight");

        DArray <char *> *themes = ListAvailableThemes ();
        int numThemes = themes->NumUsed();

        // Title

	    EclRegisterButton ( screenw - 210, screenh - 40, 200, 15, UT("mainmenu.theme.theme_options", "THEME options"), UT("mainmenu.theme.close_this_options_screen_tip", "Close this options screen"), "theme_title" );		// ReImagined (D1-bulk)
	    EclRegisterButtonCallback ( "theme_title", ReturnToMainMenuClick );
	    RiMenuMovement ( "theme_title", screenw - 210, screenh - 170 - numThemes * 20, 500 );

        // Available themes

        EclRegisterButton ( screenw - 210, screenh - 40, 200, 15, UT("mainmenu.theme.available_themes", "Available Themes"), " ", "theme_text" );		// ReImagined (D1-bulk)
        EclRegisterButtonCallbacks ( "theme_text", textbutton_draw, NULL, NULL, NULL );
        RiMenuMovement ( "theme_text", screenw - 210, screenh - 150 - numThemes * 20, 500 );
        
        // One button for each theme

        int ypos = screenh - 130;

        for ( int i = 0; i < themes->Size(); ++i ) {
            if ( themes->ValidIndex (i) ) {

                char *themeName = themes->GetData(i);
                char bname [64];
                UplinkSnprintf ( bname, sizeof ( bname ), "theme %d", i );
                EclRegisterButton ( screenw - 210, screenh - 40, 200, 15, themeName, UT("mainmenu.theme.select_this_theme_tip", "Select this theme"), bname );		// ReImagined (D1-bulk)
                EclRegisterButtonCallbacks ( bname, ThemeNameDraw, ThemeNameClick, button_click, button_highlight );
                RiMenuMovement ( bname, screenw - 210, ypos, 500 );
                ypos -= 20;

            }
        }

        // Apply button 

        EclRegisterButton ( screenw - 210, screenh - 40, 200, 15, UT("mainmenu.theme.apply", "Apply"), UT("mainmenu.theme.set_the_current_theme_tip", "Set the current theme"), "theme_apply" );		// ReImagined (D1-bulk)
        EclRegisterButtonCallback ( "theme_apply", ApplyClick );
        RiMenuMovement ( "theme_apply", screenw - 210, screenh - 90, 500 );

        // Default button 

        EclRegisterButton ( screenw - 210, screenh - 40, 200, 15, UT("mainmenu.theme.restore_default", "Restore Default"), UT("mainmenu.theme.set_the_theme_back_to_tip", "Set the theme back to standard"), "theme_default" );		// ReImagined (D1-bulk)
        EclRegisterButtonCallback ( "theme_default", DefaultClick );
        RiMenuMovement ( "theme_default", screenw - 210, screenh - 70, 500 );
        
		// Close button

		EclRegisterButton ( screenw - 60, screenh - 40, 50, 15, UT("mainmenu.theme.close", "Close"), UT("mainmenu.theme.return_to_options_menu_tip", "Return to Options menu"), "theme_return" );		// ReImagined (D1-bulk)
		EclRegisterButtonCallback ( "theme_return", ReturnToMainMenuClick );
		
        // Put some icons left of the screen for a sample

        EclRegisterButton ( -150, 300, 220, 120, UT("mainmenu.theme.userid", "userid"), " ", "theme_userid" );		// ReImagined (D1-bulk)
        button_assignbitmap ( "theme_userid", "userid.tif" );
        RiMenuMovement ( "theme_userid", 50, 300, 500 );

        EclRegisterButton ( 290, screenh + 10, 24, 24, UT("mainmenu.theme.email", "email"), " ", "theme_email" );		// ReImagined (D1-bulk)
        button_assignbitmaps ( "theme_email", "hud/email.tif", "hud/email_h.tif", "hud/email_c.tif" );
        RiMenuMovement ( "theme_email", 290, 300, 500 );

        EclRegisterButton ( 290, screenh + 50, 24, 24, UT("mainmenu.theme.finance", "finance"), " ", "theme_finance" );		// ReImagined (D1-bulk)
        button_assignbitmaps ( "theme_finance", "hud/finance.tif", "hud/finance_h.tif", "hud/finance_c.tif" );
        RiMenuMovement ( "theme_finance", 290, 332, 500 );

        EclRegisterButton ( 290, screenh + 90, 24, 24, UT("mainmenu.theme.hardware", "hardware"), " ", "theme_hardware" );		// ReImagined (D1-bulk)
        button_assignbitmaps ( "theme_hardware", "hud/hardware.tif", "hud/hardware_h.tif", "hud/hardware_c.tif" );
        RiMenuMovement ( "theme_hardware", 290, 364, 500 );

        EclRegisterButton ( 290, screenh + 130, 24, 24, UT("mainmenu.theme.status", "status"), " ", "theme_status" );		// ReImagined (D1-bulk)
        button_assignbitmaps ( "theme_status", "hud/status.tif", "hud/status_h.tif", "hud/status_c.tif" );
        RiMenuMovement ( "theme_status", 290, 396, 500 );

	}

}

void ThemeInterface::Remove ()
{

	if ( IsVisible () ) {

		EclRemoveButton ( "theme_title" );
        EclRemoveButton ( "theme_text" );
        EclRemoveButton ( "theme_name" );
        EclRemoveButton ( "theme_default" );
        EclRemoveButton ( "theme_apply" );
        EclRemoveButton ( "theme_return" );        

        if ( themes ) {

            for ( int i = 0; i < themes->Size(); ++i ) {
                if ( themes->ValidIndex(i) ) {
            
                    char bname [64];
                    UplinkSnprintf ( bname, sizeof ( bname ), "theme %d", i );
                    EclRemoveButton ( bname );

                }
            }
            
			DeleteDArrayData ( themes );
            delete themes;
            themes = NULL;
        }

        EclRemoveButton ( "theme_userid" );
        EclRemoveButton ( "theme_email" );
        EclRemoveButton ( "theme_finance" );
        EclRemoveButton ( "theme_hardware" );
        EclRemoveButton ( "theme_status" );

	}

}

void ThemeInterface::Update ()
{
}

bool ThemeInterface::IsVisible ()
{

	return ( EclGetButton ( "theme_return" ) != NULL );

}


int  ThemeInterface::ScreenID ()
{

	return MAINMENU_THEME;

}

