
/*
		S O U N D G A R D E N 

			Sound library
		 By Christopher Delay
		 and John Knottenbelt

  */

#ifndef _included_soundgarden_h
#define _included_soundgarden_h

#include <stdio.h>

//#ifdef _DEBUG
//#include "slasher.h"
//#endif


// ===========================================================================
// Core interface
// Must be implemented for each platform
//


void SgInitialise ();
void SgShutdown ();
							
void SgPlaySound ( char *filename, char *id = NULL, 
				   bool synchronised = true );				// id must be unique to each sample.
															// If NULL, filename is used.

void SgPlayMod   ( char *filename );
void SgSetModVolume ( int newvolume );						// 0 = silent, 100 = full
int  SgGetModVolume ();
bool SgModFinished ();
void SgStopMod   ();

// ReImagined (A9/D4): user volume sliders (0-100, 100 = original Dev CD level),
// pause, state. SDL_mixer backend only.
void SgSetMusicGain ( int percent );
int  SgGetMusicGain ();
void SgSetSfxGain   ( int percent );
int  SgGetSfxGain   ();
void SgPauseMod     ( bool pause );
bool SgIsModPaused  ();
bool SgIsModPlaying ();


// ===========================================================================
// Platform independant extensions
// (soundgarden.cpp)
//


void SgPlaylist_Initialise ();
void SgPlaylist_Shutdown ();
void SgPlaylist_Create ( char *playlist );
void SgPlaylist_AddSong ( char *playlist, char *songname );
void SgPlaylist_Play ( char *playlist );
void SgPlaylist_Stop ();
void SgPlaylist_NextSong ();
void SgPlaylist_RandomSong ();

// ReImagined (A9): playlist manager. Song names starting with "custom:" are plain
// files on disk (the player's own music); all others are looked up in music.dat.
void  SgPlaylist_Clear ( char *playlist );
int   SgPlaylist_NumSongs ( char *playlist );
char *SgPlaylist_GetSong ( char *playlist, int index );
bool  SgPlaylist_IsSongEnabled ( char *playlist, int index );
void  SgPlaylist_SetSongEnabled ( char *playlist, int index, bool enable );
void  SgPlaylist_SetShuffle ( bool enable );
bool  SgPlaylist_GetShuffle ();
bool  SgPlaylist_IsActive ();
char *SgPlaylist_GetCurrentSong ();
int   SgPlaylist_GetCurrentIndex ();
void  SgPlaylist_PlayIndex ( int index );
void  SgPlaylist_PreviousSong ();

void SgUpdate ();

#endif
