
/*
	Interface for van bakel library
	By Christopher Delay

  */

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>
#include <GL/glu.h> /* GLU extention library */

#include <stdio.h>
#include <assert.h>

#include "eclipse.h"
#include "interface.h"
#include "vanbakel.h"
#include "gucci.h"

#include "mmgr.h"


void Svb_initialise_interface ()
{

}

// ReImagined (GW-7): theme drawing hooks, see SvbSetDrawHooks
static SvbRectDrawHook svb_hook_button = NULL;
static SvbRectDrawHook svb_hook_track = NULL;
static SvbRectDrawHook svb_hook_bar = NULL;

void SvbSetDrawHooks ( SvbRectDrawHook button, SvbRectDrawHook track, SvbRectDrawHook bar )
{
	svb_hook_button = button;
	svb_hook_track = track;
	svb_hook_bar = bar;
}

static void Svb_track_draw ( Button *button, bool highlighted, bool clicked )
{
	if ( svb_hook_track ) svb_hook_track ( button->x, button->y, button->width, button->height, false, false );
}

void Svb_button_draw ( Button *button, bool highlighted, bool clicked )
{

	assert ( button );

	int xpos = button->x + 2;
	int ypos = (button->y + button->height / 2) + 1;
		
	if ( !( svb_hook_button && svb_hook_button ( button->x, button->y, button->width, button->height, highlighted, clicked ) ) ) {   // ReImagined (GW-7)

	glBegin ( GL_QUADS );

		if ( clicked ) glColor4f ( 0.5f, 0.5f, 1.0f, 0.6f );
		else if ( highlighted ) glColor4f ( 0.2f, 0.2f, 0.9f, 0.6f );
		else glColor4f ( 0.0f, 0.0f, 0.4f, 0.6f );
		glVertex3i ( button->x, button->y, 0 );

		if ( clicked ) glColor4f ( 0.7f, 0.7f, 1.0f, 0.6f );
		else if ( highlighted ) glColor4f ( 0.5f, 0.5f, 1.0f, 0.6f );
		else glColor4f ( 0.0f, 0.0f, 0.7f, 0.6f );
		glVertex3i ( button->x + button->width, button->y, 0 );

		if ( clicked ) glColor4f ( 0.5f, 0.5f, 1.0f, 0.6f );
		else if ( highlighted ) glColor4f ( 0.2f, 0.2f, 0.9f, 0.6f );
		else glColor4f ( 0.0f, 0.0f, 0.4f, 0.6f );
		glVertex3i ( button->x + button->width, button->y + button->height, 0 );

		if ( clicked ) glColor4f ( 0.7f, 0.7f, 1.0f, 0.6f );
		else if ( highlighted ) glColor4f ( 0.5f, 0.5f, 1.0f, 0.6f );
		else glColor4f ( 0.0f, 0.0f, 0.7f, 0.6f );
		glVertex3i ( button->x, button->y + button->height, 0 );

	glEnd ();

	}

	glColor4f ( 1.0f, 1.0f, 1.0f, 0.8f );
    GciDrawText ( xpos, ypos, button->caption, HELVETICA_10 );

}

void Svb_textbutton_draw ( Button *button, bool highlighted, bool clicked )
{

	assert ( button );

	// Clear the background
	
	glColor4f ( 0.0f, 0.0f, 0.0f, 1.0f );
		glVertex2i ( button->x,	button->y);
		glVertex2i ( button->x + button->width, button->y );
		glVertex2i ( button->x + button->width, button->y + button->height );
		glVertex2i ( button->x, button->y + button->height );
	glEnd ();

	// Draw the text

	int xpos = button->x + 2;
	int ypos = (button->y + button->height / 2) + 1;

	glColor4f ( 1.0f, 1.0f, 1.0f, 0.8f );    
    GciDrawText ( xpos, ypos, button->caption, HELVETICA_10 );

}

void Svb_column_draw ( Button *button, bool highlighted, bool clicked )
{

	assert ( button );

	int xpos = button->x + 5;
	int ypos = (button->y + button->height / 2) + 2;
		
	float scale = button->width / 50.0f;
	if ( highlighted ) scale *= 2;

	// ReImagined (A7): a CPU-starved task is drawn red (pulsing a little)

	float r = 0.0f, g = 2.0f - scale, b = scale;
	bool starved = false;                                   // ReImagined (GW-7)

	int taskindex = -1;
	char unused [32];
	if ( sscanf ( button->name, "%s %d", unused, &taskindex ) == 2 ) {
		TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( taskindex );
		if ( tw && tw->starved ) {
			float pulse = 0.75f + 0.25f * (float) ( ( (int) EclGetAccurateTime () / 250 ) % 2 );
			r = pulse; g = 0.0f; b = 0.0f;
			starved = true;                                 // ReImagined (GW-7)
			if ( highlighted ) { r = 1.0f; g = 0.2f; b = 0.2f; }
		}
	}

	if ( starved || !( svb_hook_bar && svb_hook_bar ( button->x, button->y, button->width, button->height, highlighted, clicked ) ) ) {   // ReImagined (GW-7)

	glBegin ( GL_QUADS );

		glColor4f ( r, g, b, 0.6f );
		glVertex3i ( button->x, button->y, 0 );

		glColor4f ( r, g, b, 0.6f );
		glVertex3i ( button->x + button->width, button->y, 0 );

		glColor4f ( r, g, b, 0.6f );
		glVertex3i ( button->x + button->width, button->y + button->height, 0 );

		glColor4f ( r, g, b, 0.6f );
		glVertex3i ( button->x, button->y + button->height, 0 );

	glEnd ();

	}

	glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
    GciDrawText ( xpos, ypos, button->caption, HELVETICA_10 );

}

local void Svb_button_highlight ( Button *button )
{ 

	assert ( button );

	EclHighlightButton ( button->name );
	//GciPostRedisplay ();

}

local void Svb_button_click ( Button *button )
{

	assert ( button );

	EclClickButton ( button->name );
	//GciPostRedisplay ();

}

local void Svb_decrease_click ( Button *button )
{

	assert ( button );

	int index;
	char unused [32];
	sscanf ( button->name, "%s %d", unused, &index );

	SvbChangePriority ( index, -0.2 );
	SvbCompensatePriorities ();

	SvbUpdateInterface ();
	//GciPostRedisplay ();

}

local void Svb_column_click ( Button *button )
{

	int index;
	char unused [32];
	sscanf ( button->name, "%s %d", unused, &index );

	TaskWrapper *tw = SvbGetTaskWrapperAtIndex (index);
	assert ( tw );

	SvbShowTask ( tw->pid );

}

// ReImagined (A7): the pin button. Cycles auto -> minimum -> maximum -> hold.
// The current share becomes the limit.

#define SVB_PIN_AUTO 0
#define SVB_PIN_MIN  1
#define SVB_PIN_MAX  2
#define SVB_PIN_HOLD 3

local int Svb_pin_mode ( TaskWrapper *tw )
{
	bool hasfloor = tw->floor > 0.0;
	bool hasceil  = tw->ceiling < 1.0;
	if ( hasfloor && hasceil && tw->floor >= tw->ceiling ) return SVB_PIN_HOLD;
	if ( hasfloor ) return SVB_PIN_MIN;
	if ( hasceil )  return SVB_PIN_MAX;
	return SVB_PIN_AUTO;
}

local void Svb_pin_draw ( Button *button, bool highlighted, bool clicked )
{

	assert ( button );

	int index;
	char unused [32];
	sscanf ( button->name, "%s %d", unused, &index );
	TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( index );

	int mode = tw ? Svb_pin_mode ( tw ) : SVB_PIN_AUTO;
	float r = 0.0f, g = 0.0f, b = 0.4f;
	if ( !SvbGetLimitControls () )  { r = 0.2f; g = 0.2f; b = 0.2f; }
	else if ( mode == SVB_PIN_MIN )  { r = 0.0f; g = 0.5f; b = 0.1f; }
	else if ( mode == SVB_PIN_MAX )  { r = 0.7f; g = 0.45f; b = 0.0f; }
	else if ( mode == SVB_PIN_HOLD ) { r = 0.0f; g = 0.5f; b = 0.6f; }
	if ( highlighted ) { r += 0.2f; g += 0.2f; b += 0.2f; }
	if ( clicked )     { r += 0.2f; g += 0.2f; b += 0.2f; }

	glBegin ( GL_QUADS );
		glColor4f ( r, g, b, 0.7f );
		glVertex3i ( button->x, button->y, 0 );
		glVertex3i ( button->x + button->width, button->y, 0 );
		glVertex3i ( button->x + button->width, button->y + button->height, 0 );
		glVertex3i ( button->x, button->y + button->height, 0 );
	glEnd ();

	glColor4f ( 1.0f, 1.0f, 1.0f, 0.8f );
	GciDrawText ( button->x + 2, button->y + button->height / 2 + 1, button->caption, HELVETICA_10 );

}

local void Svb_pin_click ( Button *button )
{

	assert ( button );

	int index;
	char unused [32];
	sscanf ( button->name, "%s %d", unused, &index );

	TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( index );
	if ( !tw ) return;

	if ( !SvbGetLimitControls () ) {
		SvbNotifyLimitDenied ();
		return;
	}

	double share = tw->priority;

	switch ( Svb_pin_mode ( tw ) ) {
		case SVB_PIN_AUTO: SvbClearLimits ( tw->pid ); SvbSetFloor   ( tw->pid, share ); break;
		case SVB_PIN_MIN:  SvbClearLimits ( tw->pid ); SvbSetCeiling ( tw->pid, share ); break;
		case SVB_PIN_MAX:  SvbHoldShare   ( tw->pid, share );                            break;
		default:           SvbClearLimits ( tw->pid );                                   break;
	}

}

void SvbRefreshColumn ( int taskindex )
{

	TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( taskindex );
	if ( !tw ) return;

	char name [32];
	sprintf ( name, "svb_pin %d", taskindex );
	Button *pin = EclGetButton ( name );

	if ( pin ) {
		static const char *captions [] = { "A", "m", "M", "=" };
		pin->SetCaption ( (char *) captions [ Svb_pin_mode ( tw ) ] );
		pin->SetTooltip ( (char *) ( SvbGetLimitControls () ? SvbLabelPin () : SvbLabelLocked () ) );
	}

	sprintf ( name, "svb_priority %d", taskindex );
	Button *bar = EclGetButton ( name );
	if ( bar ) bar->SetTooltip ( (char *) ( tw->starved ? SvbLabelStarved () : "" ) );

}

local void Svb_increase_click ( Button *button )
{

	assert ( button );

	int index;
	char unused [32];
	sscanf ( button->name, "%s %d", unused, &index );

	SvbChangePriority ( index, 0.2 );
	SvbCompensatePriorities ();

	SvbUpdateInterface ();
	//GciPostRedisplay ();

}

void SvbCreateColumn ( int baseX, int baseY, TaskWrapper *tw, int taskindex )
{

	if ( tw ) {

		// Create a mask button to completely cover the bar

		char name [32];
		sprintf ( name, "svb_priority_mask %d", taskindex );
		EclRegisterButton ( baseX, baseY + 8 + taskindex*15, 100, 10, "", name );
		EclRegisterButtonCallbacks ( name, svb_hook_track ? Svb_track_draw : NULL, NULL, NULL, NULL );   // ReImagined (GW-7): themed track
		
		// Create the bar

		sprintf ( name, "svb_priority %d", taskindex );
		char caption [32];
		sprintf ( caption, "%s", tw->name );
		
		EclRegisterButton ( baseX, baseY + 8 + taskindex*15, 0, 10, caption, name );
		EclRegisterButtonCallbacks ( name, Svb_column_draw, Svb_column_click, Svb_button_click, Svb_button_highlight );

		// Create the priority change buttons

		char name_decrease [32];
		char name_increase [32];
		sprintf ( name_decrease, "svb_decrease %d", taskindex );
		sprintf ( name_increase, "svb_increase %d", taskindex );

		EclRegisterButton ( baseX - 11, baseY + 8 + taskindex*15, 10, 10, "<", name_decrease );
		EclRegisterButton ( baseX + 101, baseY + 8 + taskindex*15, 10, 10, ">", name_increase );

		EclRegisterButtonCallbacks ( name_decrease, Svb_button_draw, Svb_decrease_click, Svb_button_click, Svb_button_highlight );
		EclRegisterButtonCallbacks ( name_increase, Svb_button_draw, Svb_increase_click, Svb_button_click, Svb_button_highlight );

		// ReImagined (A7): CPU limit pin

		char name_pin [32];
		sprintf ( name_pin, "svb_pin %d", taskindex );
		EclRegisterButton ( baseX + 113, baseY + 8 + taskindex*15, 10, 10, "A", "", name_pin );
		EclRegisterButtonCallbacks ( name_pin, Svb_pin_draw, Svb_pin_click, Svb_button_click, Svb_button_highlight );
		SvbRefreshColumn ( taskindex );

	}

}

void SvbRemoveColumn ( int taskindex )
{
	
	char name [32];
	sprintf ( name, "svb_priority %d", taskindex );
	
	EclRemoveButton ( name );

	char name_decrease [32];
	char name_increase [32];
	char name_mask     [32];
	sprintf ( name_decrease, "svb_decrease %d", taskindex );
	sprintf ( name_increase, "svb_increase %d", taskindex );
	sprintf ( name_mask,     "svb_priority_mask %d", taskindex );

	EclRemoveButton ( name_decrease );
	EclRemoveButton ( name_increase );
	EclRemoveButton ( name_mask );

	char name_pin [32];								// ReImagined (A7)
	sprintf ( name_pin, "svb_pin %d", taskindex );
	EclRemoveButton ( name_pin );

}

