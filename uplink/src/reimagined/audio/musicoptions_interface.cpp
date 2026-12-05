// ReImagined (A9): main menu "Music & Sound" screen, see musicoptions_interface.h

#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include <GL/gl.h>
#include <GL/glu.h>

#include "eclipse.h"
#include "soundgarden.h"
#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl.h"
#include "app/opengl_interface.h"

#include "options/options.h"

#include "mainmenu/mainmenu.h"

#include "reimagined/audio/musiclibrary.h"
#include "reimagined/audio/musicoptions_interface.h"

#if defined(__has_include)
#if __has_include("reimagined/localization/localization.h")
#include "reimagined/localization/localization.h"
#endif
#endif
#ifndef _included_reimagined_localization_h
#define UT(key, english) ((char *) (english))        // localization (D1-core) not merged yet
#endif

#define ROWS_VISIBLE 8
#define ROW_H 18

int MusicOptionsInterface::scrolloffset = 0;

static int PanelLeft ()
{
	int screenw = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" );
	return screenw / 2 - 215;
}

// Slider value from the mouse position over the bar, 0-100
static int SliderValue ( Button *button )
{
	int v = ( get_mouseX () - button->x ) * 100 / ( button->width > 0 ? button->width : 1 );
	if ( v < 0 ) v = 0;
	if ( v > 100 ) v = 100;
	return ( v < 3 ) ? 0 : ( v > 97 ? 100 : v );          // snap the ends so "off" and "original level" are easy to hit
}

static void DrawSlider ( Button *button, bool highlighted, int value )
{
	clear_draw ( button->x, button->y, button->width, button->height );

	glColor3ub ( 40, 60, 100 );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x, button->y + 5 );
		glVertex2i ( button->x + button->width, button->y + 5 );
		glVertex2i ( button->x + button->width, button->y + button->height - 5 );
		glVertex2i ( button->x, button->y + button->height - 5 );
	glEnd ();

	int fill = button->width * value / 100;
	if ( highlighted ) glColor3ub ( 120, 180, 255 ); else glColor3ub ( 81, 138, 215 );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x, button->y + 5 );
		glVertex2i ( button->x + fill, button->y + 5 );
		glVertex2i ( button->x + fill, button->y + button->height - 5 );
		glVertex2i ( button->x, button->y + button->height - 5 );
	glEnd ();

	glColor3ub ( 255, 255, 255 );
	glBegin ( GL_QUADS );
		glVertex2i ( button->x + fill - 1, button->y + 1 );
		glVertex2i ( button->x + fill + 1, button->y + 1 );
		glVertex2i ( button->x + fill + 1, button->y + button->height - 1 );
		glVertex2i ( button->x + fill - 1, button->y + button->height - 1 );
	glEnd ();
}

static void UpdateValueLabel ( const char *name, int value )
{
	Button *b = EclGetButton ( (char *) name );
	if ( !b ) return;
	char text [16];
	snprintf ( text, sizeof ( text ), "%d%%", value );
	if ( strcmp ( b->caption, text ) != 0 ) b->SetCaption ( text );
}

// ---------------------------------------------------------------------------

void MusicOptionsInterface::ReturnClick ( Button *button )
{
	app->GetMainMenu ()->RunScreen ( MAINMENU_OPTIONS );
}

void MusicOptionsInterface::MusicSliderDraw ( Button *button, bool highlighted, bool clicked )
{
	if ( clicked ) {
		RiMusic_SetMusicVolume ( SliderValue ( button ) );
	}
	DrawSlider ( button, highlighted, RiMusic_GetMusicVolume () );
	UpdateValueLabel ( "music_volume_value", RiMusic_GetMusicVolume () );
}

void MusicOptionsInterface::MusicSliderClick ( Button *button )
{
	RiMusic_SetMusicVolume ( SliderValue ( button ) );
}

void MusicOptionsInterface::EffectsSliderDraw ( Button *button, bool highlighted, bool clicked )
{
	if ( clicked ) {
		RiMusic_SetEffectsVolume ( SliderValue ( button ) );
	}
	DrawSlider ( button, highlighted, RiMusic_GetEffectsVolume () );
	UpdateValueLabel ( "effects_volume_value", RiMusic_GetEffectsVolume () );
}

void MusicOptionsInterface::EffectsSliderClick ( Button *button )
{
	RiMusic_SetEffectsVolume ( SliderValue ( button ) );
	SgPlaySound ( RsArchiveFileOpen ( (char *) "sounds/close.wav" ), (char *) "sounds/close.wav", false );   // audible feedback at the new level
}

// Text toggle: caption "ON"/"OFF" drawn as a normal button
void MusicOptionsInterface::ToggleDraw ( Button *button, bool highlighted, bool clicked )
{
	button_draw ( button, highlighted, clicked );
}

void MusicOptionsInterface::MusicEnabledClick ( Button *button )
{
	bool enable = !app->GetOptions ()->IsOptionEqualTo ( "sound_musicenabled", 1 );
	app->GetOptions ()->SetOptionValue ( "sound_musicenabled", enable ? 1 : 0 );
	if ( enable ) SgPlaylist_Play ( (char *) RI_MUSIC_PLAYLIST );
	else          SgPlaylist_Stop ();
}

void MusicOptionsInterface::ShuffleClick ( Button *button )
{
	RiMusic_SetShuffle ( !RiMusic_GetShuffle () );
}

void MusicOptionsInterface::PreviousClick ( Button *button )
{
	if ( SgPlaylist_IsActive () ) SgPlaylist_PreviousSong ();
}

void MusicOptionsInterface::PauseClick ( Button *button )
{
	RiMusic_TogglePause ();
}

void MusicOptionsInterface::NextClick ( Button *button )
{
	if ( SgPlaylist_IsActive () ) SgPlaylist_NextSong ();
	else RiMusic_EnsurePlaying ();
}

void MusicOptionsInterface::TrackToggleClick ( Button *button )
{
	int row = 0;
	sscanf ( button->name, "music_track_on %d", &row );
	int index = scrolloffset + row;
	RiMusic_SetTrackEnabled ( index, !SgPlaylist_IsSongEnabled ( (char *) RI_MUSIC_PLAYLIST, index ) );
}

void MusicOptionsInterface::TrackPlayClick ( Button *button )
{
	int row = 0;
	sscanf ( button->name, "music_track_name %d", &row );
	int index = scrolloffset + row;
	if ( !SgPlaylist_IsSongEnabled ( (char *) RI_MUSIC_PLAYLIST, index ) )
		RiMusic_SetTrackEnabled ( index, true );
	app->GetOptions ()->SetOptionValue ( "sound_musicenabled", 1 );
	SgPlaylist_PlayIndex ( index );
}

void MusicOptionsInterface::ScrollUpClick ( Button *button )
{
	if ( scrolloffset > 0 ) --scrolloffset;
}

void MusicOptionsInterface::ScrollDownClick ( Button *button )
{
	if ( scrolloffset + ROWS_VISIBLE < SgPlaylist_NumSongs ( (char *) RI_MUSIC_PLAYLIST ) ) ++scrolloffset;
}

void MusicOptionsInterface::RescanClick ( Button *button )
{
	RiMusic_RescanCustom ();
	scrolloffset = 0;
}

// ---------------------------------------------------------------------------

MusicOptionsInterface::MusicOptionsInterface ()
{
}

MusicOptionsInterface::~MusicOptionsInterface ()
{
}

void MusicOptionsInterface::Create ()
{

	if ( IsVisible () ) return;

	MainMenuScreen::Create ();

	int left = PanelLeft ();
	int y = 150;

	RegisterButton ( left, y, 430, 15, UT("mainmenu.music.title", "MUSIC & SOUND"), UT("mainmenu.music.title_tip", "Volume and soundtrack settings"), "music_title" );
	EclRegisterButtonCallbacks ( "music_title", text_draw, NULL, NULL, NULL );
	y += 25;

	// Volume sliders

	RegisterButton ( left, y, 110, 15, UT("mainmenu.music.music_volume", "Music volume"), UT("mainmenu.music.music_volume_tip", "Soundtrack volume. 100% is the original game level."), "music_volume_label" );
	EclRegisterButtonCallbacks ( "music_volume_label", text_draw, NULL, NULL, NULL );
	RegisterButton ( left + 115, y, 260, 15, "", UT("mainmenu.music.slider_tip", "Click or drag to set the volume"), "music_volume_bar" );
	EclRegisterButtonCallbacks ( "music_volume_bar", MusicSliderDraw, MusicSliderClick, button_click, button_highlight );
	RegisterButton ( left + 385, y, 45, 15, "", "", "music_volume_value" );
	EclRegisterButtonCallbacks ( "music_volume_value", text_draw, NULL, NULL, NULL );
	y += 22;

	RegisterButton ( left, y, 110, 15, UT("mainmenu.music.effects_volume", "Effects volume"), UT("mainmenu.music.effects_volume_tip", "Volume of clicks, beeps and other sound effects"), "effects_volume_label" );
	EclRegisterButtonCallbacks ( "effects_volume_label", text_draw, NULL, NULL, NULL );
	RegisterButton ( left + 115, y, 260, 15, "", UT("mainmenu.music.slider_tip", "Click or drag to set the volume"), "effects_volume_bar" );
	EclRegisterButtonCallbacks ( "effects_volume_bar", EffectsSliderDraw, EffectsSliderClick, button_click, button_highlight );
	RegisterButton ( left + 385, y, 45, 15, "", "", "effects_volume_value" );
	EclRegisterButtonCallbacks ( "effects_volume_value", text_draw, NULL, NULL, NULL );
	y += 28;

	// Music on/off, shuffle

	RegisterButton ( left, y, 140, 15, "", UT("mainmenu.music.enabled_tip", "Turn the soundtrack on or off"), "music_enabled" );
	EclRegisterButtonCallbacks ( "music_enabled", ToggleDraw, MusicEnabledClick, button_click, button_highlight );
	RegisterButton ( left + 150, y, 140, 15, "", UT("mainmenu.music.shuffle_tip", "Play tracks in random order"), "music_shuffle" );
	EclRegisterButtonCallbacks ( "music_shuffle", ToggleDraw, ShuffleClick, button_click, button_highlight );
	y += 25;

	// Now playing + transport

	RegisterButton ( left, y, 430, 15, "", "", "music_nowplaying" );
	EclRegisterButtonCallbacks ( "music_nowplaying", text_draw, NULL, NULL, NULL );
	y += 20;

	RegisterButton ( left, y, 60, 15, "<<", UT("mainmenu.music.previous_tip", "Previous track"), "music_prev" );
	EclRegisterButtonCallbacks ( "music_prev", button_draw, PreviousClick, button_click, button_highlight );
	RegisterButton ( left + 70, y, 90, 15, "", UT("mainmenu.music.pause_tip", "Pause or resume the music"), "music_pause" );
	EclRegisterButtonCallbacks ( "music_pause", button_draw, PauseClick, button_click, button_highlight );
	RegisterButton ( left + 170, y, 60, 15, ">>", UT("mainmenu.music.next_tip", "Next track"), "music_next" );
	EclRegisterButtonCallbacks ( "music_next", button_draw, NextClick, button_click, button_highlight );
	y += 28;

	// Track list

	RegisterButton ( left, y, 430, 15, UT("mainmenu.music.tracks", "Tracks  (left box: in rotation, name: play now)"), "", "music_tracks_title" );
	EclRegisterButtonCallbacks ( "music_tracks_title", text_draw, NULL, NULL, NULL );
	y += 20;

	for ( int row = 0; row < ROWS_VISIBLE; ++row ) {
		char on [32], name [32];
		snprintf ( on, sizeof ( on ), "music_track_on %d", row );
		snprintf ( name, sizeof ( name ), "music_track_name %d", row );
		RegisterButton ( left, y + row * ROW_H, 30, 15, "", UT("mainmenu.music.track_toggle_tip", "Include this track in the rotation"), on );
		EclRegisterButtonCallbacks ( on, button_draw, TrackToggleClick, button_click, button_highlight );
		RegisterButton ( left + 35, y + row * ROW_H, 365, 15, "", UT("mainmenu.music.track_play_tip", "Play this track now"), name );
		EclRegisterButtonCallbacks ( name, button_draw, TrackPlayClick, button_click, button_highlight );
	}
	RegisterButton ( left + 405, y, 25, 15, "^", UT("mainmenu.music.scroll_up_tip", "Scroll up"), "music_scroll_up" );
	EclRegisterButtonCallbacks ( "music_scroll_up", button_draw, ScrollUpClick, button_click, button_highlight );
	RegisterButton ( left + 405, y + ( ROWS_VISIBLE - 1 ) * ROW_H, 25, 15, "v", UT("mainmenu.music.scroll_down_tip", "Scroll down"), "music_scroll_down" );
	EclRegisterButtonCallbacks ( "music_scroll_down", button_draw, ScrollDownClick, button_click, button_highlight );
	y += ROWS_VISIBLE * ROW_H + 10;

	// Custom tracks

	char hint [512];
	snprintf ( hint, sizeof ( hint ), "%s %s", UT("mainmenu.music.custom_hint", "Add your own music (ogg, mp3, flac, wav, mod, xm, it, s3m) to:"), RiMusic_GetCustomDir () );
	RegisterButton ( left, y, 430, 15, hint, UT("mainmenu.music.custom_hint_tip", "Drop files into this folder, then press Rescan"), "music_custom_hint" );
	EclRegisterButtonCallbacks ( "music_custom_hint", text_draw, NULL, NULL, NULL );
	y += 20;

	RegisterButton ( left, y, 180, 15, UT("mainmenu.music.rescan", "Rescan custom tracks"), UT("mainmenu.music.rescan_tip", "Look for new or removed files in the music folder"), "music_rescan" );
	EclRegisterButtonCallbacks ( "music_rescan", button_draw, RescanClick, button_click, button_highlight );
	RegisterButton ( left + 380, y, 50, 15, UT("mainmenu.music.close", "Close"), UT("mainmenu.music.close_tip", "Return to the Options menu"), "music_close" );
	EclRegisterButtonCallbacks ( "music_close", button_draw, ReturnClick, button_click, button_highlight );

	scrolloffset = 0;
	BuildTrackRows ();
	RefreshText ();

}

void MusicOptionsInterface::BuildTrackRows ()
{
	int n = SgPlaylist_NumSongs ( (char *) RI_MUSIC_PLAYLIST );
	if ( scrolloffset > n - ROWS_VISIBLE ) scrolloffset = n - ROWS_VISIBLE;
	if ( scrolloffset < 0 ) scrolloffset = 0;

	for ( int row = 0; row < ROWS_VISIBLE; ++row ) {
		char on [32], name [32];
		snprintf ( on, sizeof ( on ), "music_track_on %d", row );
		snprintf ( name, sizeof ( name ), "music_track_name %d", row );
		Button *onb = EclGetButton ( on );
		Button *nameb = EclGetButton ( name );
		if ( !onb || !nameb ) continue;

		int index = scrolloffset + row;
		char *song = SgPlaylist_GetSong ( (char *) RI_MUSIC_PLAYLIST, index );
		if ( song ) {
			char title [300];
			RiMusic_DisplayName ( song, title, sizeof ( title ) );
			char caption [340];
			bool playing = SgPlaylist_IsActive () && SgPlaylist_GetCurrentIndex () == index;
			snprintf ( caption, sizeof ( caption ), "%s%s%s", playing ? "> " : "", title, RiMusic_IsCustom ( song ) ? "  (custom)" : "" );
			if ( strcmp ( nameb->caption, caption ) != 0 ) nameb->SetCaption ( caption );
			const char *mark = SgPlaylist_IsSongEnabled ( (char *) RI_MUSIC_PLAYLIST, index ) ? "[X]" : "[ ]";
			if ( strcmp ( onb->caption, mark ) != 0 ) onb->SetCaption ( (char *) mark );
		}
		else {
			if ( nameb->caption [0] ) nameb->SetCaption ( "" );
			if ( onb->caption [0] ) onb->SetCaption ( "" );
		}
	}
}

void MusicOptionsInterface::RefreshText ()
{
	Button *b;

	if ( ( b = EclGetButton ( "music_enabled" ) ) ) {
		const char *t = app->GetOptions ()->IsOptionEqualTo ( "sound_musicenabled", 1 ) ? "Music: ON" : "Music: OFF";
		if ( strcmp ( b->caption, t ) != 0 ) b->SetCaption ( (char *) t );
	}
	if ( ( b = EclGetButton ( "music_shuffle" ) ) ) {
		const char *t = RiMusic_GetShuffle () ? "Shuffle: ON" : "Shuffle: OFF";
		if ( strcmp ( b->caption, t ) != 0 ) b->SetCaption ( (char *) t );
	}
	if ( ( b = EclGetButton ( "music_pause" ) ) ) {
		const char *t = SgIsModPaused () ? "Resume" : "Pause";
		if ( strcmp ( b->caption, t ) != 0 ) b->SetCaption ( (char *) t );
	}
	if ( ( b = EclGetButton ( "music_nowplaying" ) ) ) {
		char text [400] = "";
		if ( SgPlaylist_IsActive () && SgIsModPlaying () ) {
			char title [300];
			RiMusic_DisplayName ( SgPlaylist_GetCurrentSong (), title, sizeof ( title ) );
			snprintf ( text, sizeof ( text ), "%s %s%s", UT("mainmenu.music.now_playing", "Now playing:"), title, SgIsModPaused () ? " (paused)" : "" );
		}
		else
			snprintf ( text, sizeof ( text ), "%s", UT("mainmenu.music.nothing_playing", "Nothing playing") );
		if ( strcmp ( b->caption, text ) != 0 ) b->SetCaption ( text );
	}
}

void MusicOptionsInterface::Remove ()
{
	if ( IsVisible () ) {
		MainMenuScreen::Remove ();
	}
}

void MusicOptionsInterface::Update ()
{
	if ( !IsVisible () ) return;
	BuildTrackRows ();
	RefreshText ();
}

bool MusicOptionsInterface::IsVisible ()
{
	return EclGetButton ( "music_close" ) != NULL;
}

int MusicOptionsInterface::ScreenID ()
{
	return MAINMENU_MUSICOPTIONS;
}
