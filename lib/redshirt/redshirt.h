
/*

  RedShirt library

	Designed to encrypt and decrypt sensitive files,
	such as save games or data files

  */


#ifndef _included_redshirt_h
#define _included_redshirt_h

#include <stdio.h>

#include "tosser.h"

//#ifdef _DEBUG
//#include "slasher.h"
//#endif


// ============================================================
// Basic routines =============================================


void RsInitialise ( char *apppath );                                            // Creates a temp directory
void RsCleanUp ();																// Deletes all created files



// ============================================================
// Encryption routines ========================================



bool RsFileExists		( char *filename );
bool RsFileEncrypted	( char *filename );
bool RsFileEncryptedNoVerify ( char *filename );


bool RsEncryptFile		( char *filename );						// Overwrites origional with encrypted
bool RsDecryptFile		( char *filename );						// Overwrites origional with decrypted


FILE *RsFileOpen		( char *filename, char *mode = "rb" );		// preserves origional
void  RsFileClose		( char *filename, FILE *file );



// ============================================================
// Archive file routines ======================================


bool RsLoadArchive			( char *filename );

FILE *RsArchiveFileOpen		( char *filename, char *mode );		      // Looks for file apppath/filename					
char *RsArchiveFileOpen		( char *filename );					      // Opens from filename first, then from zip file
bool RsArchiveFileLoaded	( char *filename );

void RsArchiveFileClose		( char *filename, FILE *file = NULL );

void RsCloseArchive			( char *filename );									// Frees all memory (how nice)

DArray <char *> *RsListArchive ( char *path = NULL, char *filter = NULL );


// ============================================================
// ReImagined (D2-a): overlays (mods) =========================
//
// An overlay is a folder or a .zip archive whose files shadow the game's own
// data. RsArchiveFileOpen, RsArchiveFileLoaded and RsListArchive look in the
// overlays first, newest mount first, then in loose files under the app path,
// then in the .dat archives. Paths inside an overlay mirror the game's paths:
// <mod>/data/software/foo.json is found as "data/software/foo.json".


// path: a folder (with or without a trailing slash) or a .zip file.
// label: shown in log messages. Returns the new layer number (1, 2, ...),
// or 0 if the path could not be mounted.
int  RsMountOverlay		( const char *path, const char *label );

int  RsOverlayCount		();
const char *RsOverlayLabel ( int layer );							// 1-based, "" if out of range

// Which layer provides 'filename': N = overlay N, 0 = base game (loose file
// or .dat archive), -1 = nowhere.
int  RsArchiveFileLayer	( char *filename );

void RsUnmountAllOverlays ();

#endif
