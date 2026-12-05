
/*

  B U N G L E 

	Zip file access library
	By Christopher Delay

  */


#ifndef _included_bungle_h
#define _included_bungle_h

#include <stdio.h>

#include "tosser.h"

//#ifdef _DEBUG
//#include "slasher.h"
//#endif


bool BglOpenZipFile ( char *zipfile, char *apppath, char *id = NULL );
bool BglOpenZipFile ( FILE *zipfile, char *apppath, char *id = NULL );

bool BglFileLoaded  ( char *filename );
bool BglExtractFile ( char *filename, char *target = NULL );

void BglCloseZipFile ( char *id );

void BglExtractAllFiles ( char *zipfile );

DArray <char *> *BglListFiles ( char *path, char *directory = NULL, char *filter = NULL );

void BglCloseAllFiles();


// ReImagined (D2-a): mod archives.
//
// BglOpenZipArchive reads a standard ZIP (central directory, entries stored or
// deflated, data descriptors allowed) such as one made by Windows Explorer or
// 7-Zip. Every file inside is registered under apppath + its name, tagged with
// id so BglCloseZipFile ( id ) unloads it again. Returns false if the file is not
// a readable ZIP. Entries that are encrypted, use another compression method or
// fail their CRC check are skipped with a message.
bool BglOpenZipArchive ( const char *zipfile, const char *apppath, const char *id );

// Reads one entry of a ZIP file into a new[]-allocated, zero-terminated buffer
// without registering anything. Name matching ignores case and slash direction.
// Returns NULL if the archive or entry is missing. Free with delete [].
char *BglReadZipEntry ( const char *zipfile, const char *entryname, int *size );

// Registers one in-memory file. Takes ownership of data (new[]-allocated, size
// bytes plus a terminating zero). A file already registered under the same name
// is replaced.
void BglRegisterFile ( const char *fullfilename, char *data, int size, const char *id );

#endif
