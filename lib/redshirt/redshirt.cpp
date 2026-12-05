// -*- tab-width:4 c-file-style:"cc-mode" -*-
#ifdef WIN32
#include <direct.h>
#include <io.h>
#include <sys/types.h>		// ReImagined (D2-a): _stat for overlays
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#endif

#include <string.h>
#include <assert.h>
#include <stdlib.h>

#include "bungle.h"
#include "tosser.h"
#include "redshirt.h"
#include "hash.h"

#include "mmgr.h"


const char marker  [] = "REDSHIRT\x0";
const char marker2 [] = "REDSHRT2\x0";
const int SIZE_MARKER = 9;

const int SIZE_RSFILENAME = 256;

static char tempfilename [SIZE_RSFILENAME] = "";                         // Returned by RsArchiveFileOpen
static char rsapppath [SIZE_RSFILENAME] = "";
static char tempdir[SIZE_RSFILENAME] = "";
static bool rsInitialised = false;

// ReImagined (D2-a): overlay lookup, defined at the end of this file.
static bool RsOverlayFind ( const char *filename, char *diskpath, size_t disksize, char *bunglekey, size_t keysize );
static void RsOverlayList ( DArray <char *> *result, const char *path, const char *filter );

#define BUFFER_SIZE 16384

typedef void filterFunc(unsigned char *, unsigned);
typedef bool headerFunc(FILE *);

// filterStream:
// transfers all the data from input to output via filterFunc(buffer, length)
bool filterStream(FILE *input, FILE *output, filterFunc *filterFunc)
{
	unsigned char buffer[BUFFER_SIZE];

	do {
		size_t bytesread = fread(buffer, 1, BUFFER_SIZE, input);
		if (bytesread <= 0)
			break;

		filterFunc(buffer, (unsigned) bytesread);

		if (fwrite(buffer, 1, bytesread, output) < bytesread) 
			return false;

	} while (true);

	return true;
};

static unsigned int RsFileCheckSum ( FILE *input, unsigned char *hashbuffer, unsigned int hashsize )
{

	unsigned char buffer [ BUFFER_SIZE ];

	void *context = HashInitial ();

	size_t bytesread;
	while ( ( bytesread = fread ( buffer, 1, BUFFER_SIZE, input ) ) > 0 ) {
		HashData ( context, buffer, (unsigned int) bytesread );
	}

	return HashFinal ( context, hashbuffer, hashsize );

}

bool writeRsEncryptedCheckSum ( FILE *output )
{

	bool result = false;

	unsigned int hashsize = HashResultSize ();
	unsigned char *hashbuffer = new unsigned char [ hashsize ];

	fseek ( output, SIZE_MARKER + hashsize, SEEK_SET );

	if ( RsFileCheckSum ( output, hashbuffer, hashsize ) == hashsize ) {
		fseek ( output, SIZE_MARKER, SEEK_SET );
		result = ( fwrite ( hashbuffer, hashsize, 1, output ) == 1 );
	}

	delete [] hashbuffer;

	return result;

}

void encryptBuffer(unsigned char *buffer, unsigned length)
{
	// Decrypt each byte in the buffer.
	
	for (unsigned i = 0; i < length; i++)
		buffer[i] += 128;
}

void decryptBuffer(unsigned char *buffer, unsigned int length)
{
	// Decrypt each byte in the buffer.
	
	for (unsigned i = 0; i < length; i++)
		buffer[i] -= 128;
}

bool RsFileExists  ( char *filename )
{

	FILE *file = fopen ( filename, "r" );

	bool success = file ? true : false;

	if ( success ) fclose ( file );

	return success;

}

bool readRsEncryptedHeader( FILE *input )
{

	bool result = false;

	char newmarker [SIZE_MARKER];
	if ( fread ( newmarker, SIZE_MARKER, 1, input ) == 1 ) {
		if ( strcmp ( newmarker, marker2 ) == 0 ) {
			unsigned int hashsize = HashResultSize ();
			unsigned char *hashbuffer = new unsigned char [ hashsize ];
			result = ( fread ( hashbuffer, hashsize, 1, input ) == 1 );
			delete [] hashbuffer;
		}
		else if ( strcmp ( newmarker, marker ) == 0 ) {
			result = true;
		}
	}

	return result;

}

bool writeRsEncryptedHeader ( FILE *output )
{

	bool result = false;

	if ( fwrite ( marker2, SIZE_MARKER, 1, output ) == 1 ) {
		unsigned int hashsize = HashResultSize ();
		unsigned char *hashbuffer = new unsigned char [ hashsize ];
		memset ( hashbuffer, 0, hashsize );
		result = ( fwrite ( hashbuffer, hashsize, 1, output ) == 1 );
		delete [] hashbuffer;
	}

	return result;

}

bool noHeader( FILE * )
{
	// Useful for a no-operation
	return true;
}

bool RsFileEncryptedNoVerify ( char *filename )
{

	FILE *input = fopen ( filename, "rb" );
	if ( !input ) return false;

	bool result = readRsEncryptedHeader ( input );

	fclose ( input );

	return result;

}

bool RsFileEncrypted ( char *filename )
{
	
	FILE *input = fopen ( filename, "rb" );
	if ( !input ) return false;

	bool result = false;

	char newmarker [SIZE_MARKER];
	if ( fread ( newmarker, SIZE_MARKER, 1, input ) == 1 ) {
		if ( strcmp ( newmarker, marker2 ) == 0 ) {
			unsigned int hashsize = HashResultSize ();
			unsigned char *hashbuffer = new unsigned char [ hashsize ];

			if ( fread ( hashbuffer, hashsize, 1, input ) == 1 ) {
				unsigned char *hashbuffer2 = new unsigned char [ hashsize ];
				unsigned int retsize = RsFileCheckSum ( input, hashbuffer2, hashsize );
				if ( retsize > 0 && memcmp ( hashbuffer, hashbuffer2, retsize ) == 0 )
					result = true;

				delete [] hashbuffer2;
			}

			delete [] hashbuffer;
		}
		else if ( strcmp ( newmarker, marker ) == 0 ) {
			result = true;
		}
	}

	fclose ( input );

	return result;

}

// filterFile: 
//   takes input file (infile) and produces outfile
//
//   readHeader is a function which attempts to read the header
//   and returns true on success.
//
//   writeHeader is a function which attemps to write the header
//   and returns true on success.
//
//   filterFunc is a function which is used to transform the
//   bytes in the file.
//
//   returns true on success. Deletes outfile on failure.

bool filterFile( char *infile, char *outfile, 
				 headerFunc *readHeader, 
				 headerFunc *writeHeader, 
				 headerFunc *writeChecksum, 
				 filterFunc *filter)
{
	FILE *input = fopen ( infile, "rb" );
	if ( !input ) 
		return false;

	// Read header from input file
	if (!readHeader(input)) {
		printf("redshirt: failed to read header!");
		fclose(input);
		return false;
	}

	FILE *output = fopen ( outfile, "w+b" );
    if ( !output ) {
        fclose ( input );
        return false;
    }

	// Set completely unbuffered (we do our own)
	//setvbuf(input, NULL, _IONBF, 0);
	//setvbuf(output, NULL, _IONBF, 0);

	// Write header into output file
	if (!writeHeader(output)) {
		printf("redshirt: failed to write header!");
		fclose(input);
		fclose(output);
		remove(outfile);
		return false;
	}
		
	if (!filterStream(input, output, filter)){
		printf("redshirt: failed to write containning bytes!");
		fclose(input);
		fclose(output);
		remove(outfile);
		return false;
	}

	// Write checksum into output file
	if (!writeChecksum(output)) {
		printf("redshirt: failed to write checksum!");
		fclose(input);
		fclose(output);
		remove(outfile);
		return false;
	}

	fclose ( input );
	fclose ( output );

	return true;
}

// filterFileInPlace
// process a file in place, temporary file = filename++ext
// see filterFile for description of readHeader, writeHeader and filterFunc

bool filterFileInPlace( char *filename, char *ext, 				 
						headerFunc *readHeader, 
						headerFunc *writeHeader, 
						headerFunc *writeChecksum, 
						filterFunc *filterFunc)
{
	char tempfilename [SIZE_RSFILENAME];
	sprintf ( tempfilename, "%s%s", filename, ext );

	if (filterFile(filename, tempfilename, readHeader, writeHeader, writeChecksum, filterFunc)) {
		remove(filename);
		rename(tempfilename, filename);
		return true;
	}
	else {
		printf( "Redshirt ERROR : Failed to write output file\n" );
		return false;
	}
}

// RsEncryptFile: encrypts a file in-place
bool RsEncryptFile ( char *filename )
{
	return filterFileInPlace(filename, ".e", noHeader, writeRsEncryptedHeader, writeRsEncryptedCheckSum, encryptBuffer);
}

// RsDecryptFile: decrypt a file in-place
bool RsDecryptFile ( char *filename )
{
	if ( !RsFileEncrypted ( filename ) ) {
		// Not encrypted, so nothing to do
		return true;
	}

	return filterFileInPlace(filename, ".d", readRsEncryptedHeader, noHeader, noHeader, decryptBuffer);
};

const char *RsBasename(const char *filename)
{
	// Return the basename of the file (minus any directory prefixes)
	const char *p = filename;
	do {
		// Search for the next forward- or backslash
		const char *slash = strchr(p, '/');
		if (slash == NULL)
			slash = strchr(p, '\\');

		// Didn't find one, quit out
		if (slash == NULL)
			break;
		
		p = slash + 1;
	} while (true);

	return p;
}

FILE *RsFileOpen ( char *filename, char *mode )
{

	if ( !RsFileExists ( filename ) ) return NULL;

	if ( !RsFileEncrypted ( filename ) ) {

		// Not encrypted, so just open it
		FILE *file = fopen ( filename, mode );
		return file;

	}
    else {

	    char dfilename [SIZE_RSFILENAME];
	    sprintf ( dfilename, "%s%s.d", tempdir, RsBasename(filename) );
		
		if (filterFile(filename, dfilename, readRsEncryptedHeader, noHeader, noHeader, decryptBuffer)) {
			// Open the result and return it
			FILE *result = fopen ( dfilename, mode );
			return result;
		}
		else {
			printf ( "Redshirt ERROR : Failed to write to output file\n" );
			return NULL;
		}
    }
}

void RsFileClose ( char *filename, FILE *file )
{

	fclose ( file );

	// Delete any decrypted versions

	char dfilename [SIZE_RSFILENAME];
	sprintf ( dfilename, "%s.d", filename );

	int result = remove ( dfilename );

}


bool RsLoadArchive ( char *filename )
{

	char fullfilename [SIZE_RSFILENAME];
	sprintf ( fullfilename, "%s%s", rsapppath, filename );

	FILE *archive = RsFileOpen ( fullfilename, "rb" );

	if ( !archive ) {
		int len = (int) strlen ( rsapppath );
		if ( len >= 5 ) {
			char c1 = rsapppath[ len - 5 ];
			char c2 = rsapppath[ len - 4 ];
			char c3 = rsapppath[ len - 3 ];
			char c4 = rsapppath[ len - 2 ];
			char c5 = rsapppath[ len - 1 ];

			if ( ( c1 == '\\' || c1 == '/' ) &&
			     ( c2 == 'l' || c2 == 'L' ) &&
			     ( c3 == 'i' || c3 == 'I' ) &&
			     ( c4 == 'b' || c4 == 'B' ) &&
				 ( c5 == '\\' || c5 == '/' ) ) {

				fullfilename[ len - 4 ] = '\0';
				strcat( fullfilename, filename );
				archive = RsFileOpen ( fullfilename, "rb" );
			}
		}

		if ( !archive ) return false;
	}

	bool result = BglOpenZipFile ( archive, rsapppath, filename );						// use the short filename as the id

	RsFileClose ( filename, archive );

	if ( result ) printf ( "Successfully loaded data archive %s\n", filename );
	else		  printf ( "Failed to load data archive %s\n", filename );

	return result;
}

FILE *RsArchiveFileOpen	( char *filename, char *mode )
{

	FILE *file = NULL;
	char *fname = RsArchiveFileOpen ( filename );

	if ( fname ) {
		//printf( "Opening file %s\n", fname );
		file = fopen ( fname, mode );
	}

	return file;

}

char *RsArchiveFileOpen ( char *filename )
{

    //
    // WARNING
    // This function returns tempfilename - a static string
    // belonging to this library, which changes at every call
    //

	char fullfilename [SIZE_RSFILENAME];
	sprintf ( fullfilename, "%s%s", rsapppath, filename );

	// ReImagined (D2-a): mod overlays win over loose files and .dat archives.
	// A folder overlay returns its own file; an archive overlay is looked up
	// in bungle under its key and extracted below like any archived file.
	{
		char overlaydisk [SIZE_RSFILENAME];
		char overlaykey [SIZE_RSFILENAME];
		if ( RsOverlayFind ( filename, overlaydisk, sizeof(overlaydisk), overlaykey, sizeof(overlaykey) ) ) {
			if ( overlaydisk [0] ) {
				strcpy ( tempfilename, overlaydisk );
				return tempfilename;
			}
			strcpy ( fullfilename, overlaykey );
			goto extractfromarchive;
		}
	}

	//
	// Look to see if the file exists
	// If it does, just return its filename for use
	//

	//printf( "Trying file %s: ", fullfilename );

	if ( RsFileExists ( fullfilename ) ) {

		//printf( "Found.\n" );
        strcpy ( tempfilename, fullfilename );
        return tempfilename;

	}

	//
	// Now look in our data files for the file
	// Extract it to a temporary file in the same direcory if we find it
	//

extractfromarchive:		// ReImagined (D2-a): archive overlays join here

	if ( BglFileLoaded ( fullfilename ) ) {

		char *extension = strrchr ( fullfilename, '.' );
		assert (extension);
		
		int attempt = 0;
		bool success = false;
		char targetfilename [SIZE_RSFILENAME];

		while ( !success && attempt < 3 ) {
			sprintf ( targetfilename, "%stemp%d%s", tempdir, attempt, extension );
			success = BglExtractFile ( fullfilename, targetfilename );
			++attempt;
		}
		
		if ( success ) {
			strcpy ( tempfilename, targetfilename );
            //printf( "Found as %s.\n", targetfilename );
			return tempfilename;
		}
	
		//printf( "Loaded, but no success.\n" );

	} else {
		//printf( "Not loaded.\n" );
	}

	//
	// Ooops - the file is nowhere to be found
	//

	printf ( "REDSHIRT : Failed to load file : %s\n", fullfilename );
	return NULL;

}

bool RsArchiveFileLoaded ( char *filename )
{

	char fullfilename [SIZE_RSFILENAME];
	sprintf ( fullfilename, "%s%s", rsapppath, filename );

	if ( RsFileExists ( fullfilename ) ) return true;
	if ( BglFileLoaded ( fullfilename ) ) return true;
	if ( RsOverlayFind ( filename, NULL, 0, NULL, 0 ) ) return true;		// ReImagined (D2-a)

	return false;

}

void RsArchiveFileClose	( char *filename, FILE *file )
{

	if ( file ) fclose ( file );

	char *extension = strrchr ( filename, '.' );
	assert (extension);
		
	char targetfilename [SIZE_RSFILENAME];
	int attempt = 0;

	while ( attempt < 3 ) {
		sprintf ( targetfilename, "%stemp%d%s", tempdir, attempt, extension );
		int result = remove ( targetfilename );
		++attempt;
	}

}

void RsCloseArchive	( char *filename )
{

	BglCloseZipFile ( filename );

}

bool RsMakeDirectory ( const char *dirname )
{
#ifdef WIN32
	return _mkdir ( dirname ) == 0;
#else
	return mkdir ( dirname, 0700 ) == 0;
#endif
}

void RsDeleteDirectory ( const char *dirname )
{

#ifdef WIN32
    _rmdir ( dirname );
#else
    rmdir( dirname );
#endif

}


void RsInitialise ( char *newapppath )
{
    sprintf ( rsapppath, "%s", newapppath );

    // create a temp directory

#ifdef WIN32
    sprintf ( tempdir, "%stemp/", rsapppath );
    RsMakeDirectory ( tempdir );
#else
	// Try in the current directory

    sprintf ( tempdir, "%stemp/", rsapppath );
    if (!RsMakeDirectory ( tempdir )) {
		// Try in /tmp

		strcpy(tempdir, "/tmp/uplink-XXXXXX");

		if (mkdtemp(tempdir) == NULL) {
			printf( "Failed to make temporary directory\n");
			abort();
		}

		strcat(tempdir, "/");
	}
#endif

	rsInitialised = true;

	// clean up, even on aborts
	atexit(RsCleanUp); 
}

void RsCleanUp ()
{
	if (!rsInitialised) 
		return;

	rsInitialised = false;

    // Delete all files in the temp directory

#ifdef WIN32

	char searchstring [SIZE_RSFILENAME];
	sprintf ( searchstring, "%s*.*", tempdir );

	_finddata_t thisfile;
	intptr_t fileindex = _findfirst ( searchstring, &thisfile );

	int exitmeplease = 0;

	while ( fileindex != -1 && !exitmeplease ) {

        if ( thisfile.attrib & _A_NORMAL || thisfile.attrib & _A_ARCH ) {

            char fullfilename [SIZE_RSFILENAME];
            sprintf ( fullfilename, "%s%s", tempdir, thisfile.name );
            int result = remove ( fullfilename );

        }

        exitmeplease = _findnext ( fileindex, &thisfile );

	}

	if ( fileindex != -1 )
		_findclose ( fileindex );

#else
    {
	DIR *dir = opendir( tempdir );
	if (dir != NULL) {
	    struct dirent *entry = readdir ( dir );

	    while (entry != NULL) {
                
			char fullfilename [SIZE_RSFILENAME];
			sprintf ( fullfilename, "%s%s", tempdir, entry->d_name );
                
			remove ( fullfilename );

    		entry = readdir ( dir );
	    
	    }
	  
	    closedir( dir );
	}
    }
#endif

    // Delete the temp directory

    RsDeleteDirectory ( tempdir );

	BglCloseAllFiles();
	RsUnmountAllOverlays ();		// ReImagined (D2-a)

}


DArray <char *> *RsListArchive ( char *path, char *filter )
{

    DArray <char *> *result = BglListFiles ( rsapppath, path, filter );

    // Strip rsapppath from every result

    for ( int i = 0; i < result->Size(); ++i ) {
        if ( result->ValidIndex(i) ) {

            char *thisResult = result->GetData(i);
            char *newResult = new char [strlen(thisResult) - strlen(rsapppath) + 1];
            strcpy ( newResult, thisResult + strlen(rsapppath) );
            result->PutData( newResult, i );

        }
    }

    RsOverlayList ( result, path, filter );		// ReImagined (D2-a): files from mod overlays

    return result;

}



// ============================================================
// ReImagined (D2-a): overlays (mods)
//
// Folder overlays are read straight from disk. Archive overlays are loaded
// into bungle under the key prefix "@overlay<N>/" so they never collide with
// the base game's files, and are extracted to the temp folder on open like
// the .dat files.

struct RsOverlay
{
	char path [SIZE_RSFILENAME];		// folder (ending in '/') or archive file
	char label [128];
	char prefix [32];				// bungle key prefix for archives, "" for folders
	bool isarchive;
};

static LList <RsOverlay *> rsoverlays;

static bool RsOverlayIsDirectory ( const char *path )
{
#ifdef WIN32
	struct _stat st;
	char trimmed [SIZE_RSFILENAME];
	strncpy ( trimmed, path, sizeof(trimmed) - 1 );
	trimmed [sizeof(trimmed) - 1] = '\0';
	size_t len = strlen ( trimmed );
	while ( len > 3 && ( trimmed [len-1] == '/' || trimmed [len-1] == '\\' ) ) trimmed [--len] = '\0';
	return _stat ( trimmed, &st ) == 0 && ( st.st_mode & _S_IFDIR );
#else
	struct stat st;
	return stat ( path, &st ) == 0 && S_ISDIR ( st.st_mode );
#endif
}

int RsMountOverlay ( const char *path, const char *label )
{
	if ( !path || !*path ) return 0;
	if ( strlen ( path ) + 2 >= SIZE_RSFILENAME ) {
		printf ( "REDSHIRT : Overlay path too long: %s\n", path );
		return 0;
	}

	RsOverlay *ov = new RsOverlay;
	memset ( ov, 0, sizeof(RsOverlay) );
	strncpy ( ov->label, label ? label : path, sizeof(ov->label) - 1 );

	int layer = rsoverlays.Size () + 1;

	if ( RsOverlayIsDirectory ( path ) ) {
		strcpy ( ov->path, path );
		size_t len = strlen ( ov->path );
		if ( ov->path [len-1] != '/' && ov->path [len-1] != '\\' ) strcat ( ov->path, "/" );
		ov->isarchive = false;
	}
	else {
		strcpy ( ov->path, path );
		sprintf ( ov->prefix, "@overlay%d/", layer );
		ov->isarchive = true;
		if ( !BglOpenZipArchive ( ov->path, ov->prefix, ov->prefix ) ) {
			printf ( "REDSHIRT : Failed to mount overlay %s\n", path );
			delete ov;
			return 0;
		}
	}

	rsoverlays.PutDataAtEnd ( ov );
	printf ( "Mounted overlay %d : %s (%s)\n", layer, ov->label, ov->isarchive ? "archive" : "folder" );
	return layer;
}

int RsOverlayCount ()
{
	return rsoverlays.Size ();
}

const char *RsOverlayLabel ( int layer )
{
	if ( layer < 1 || layer > rsoverlays.Size () ) return "";
	return rsoverlays.GetData ( layer - 1 )->label;
}

void RsUnmountAllOverlays ()
{
	for ( int i = 0; i < rsoverlays.Size (); ++i ) {
		RsOverlay *ov = rsoverlays.GetData ( i );
		if ( ov->isarchive ) BglCloseZipFile ( ov->prefix );
		delete ov;
	}
	rsoverlays.Empty ();
}

// Finds 'filename' in the overlays, newest first. On success fills diskpath
// (folder overlays) or bunglekey (archive overlays; diskpath is then ""),
// either may be NULL. Returns the 1-based layer, or 0 if not found.
static int RsOverlayFindLayer ( const char *filename, char *diskpath, size_t disksize, char *bunglekey, size_t keysize )
{
	if ( !filename || !*filename ) return 0;
	if ( strstr ( filename, ".." ) ) return 0;			// never look outside a mod

	for ( int i = rsoverlays.Size () - 1; i >= 0; --i ) {
		RsOverlay *ov = rsoverlays.GetData ( i );
		char full [SIZE_RSFILENAME];
		if ( strlen ( ov->path ) + strlen ( filename ) + 1 >= sizeof(full) ) continue;

		if ( ov->isarchive ) {
			sprintf ( full, "%s%s", ov->prefix, filename );
			if ( BglFileLoaded ( full ) ) {
				if ( diskpath && disksize ) diskpath [0] = '\0';
				if ( bunglekey && keysize ) { strncpy ( bunglekey, full, keysize - 1 ); bunglekey [keysize-1] = '\0'; }
				return i + 1;
			}
		}
		else {
			sprintf ( full, "%s%s", ov->path, filename );
			FILE *f = fopen ( full, "rb" );
			if ( f ) {
				fclose ( f );
				if ( diskpath && disksize ) { strncpy ( diskpath, full, disksize - 1 ); diskpath [disksize-1] = '\0'; }
				if ( bunglekey && keysize ) bunglekey [0] = '\0';
				return i + 1;
			}
		}
	}
	return 0;
}

static bool RsOverlayFind ( const char *filename, char *diskpath, size_t disksize, char *bunglekey, size_t keysize )
{
	return RsOverlayFindLayer ( filename, diskpath, disksize, bunglekey, keysize ) > 0;
}

int RsArchiveFileLayer ( char *filename )
{
	int layer = RsOverlayFindLayer ( filename, NULL, 0, NULL, 0 );
	if ( layer > 0 ) return layer;

	char fullfilename [SIZE_RSFILENAME];
	sprintf ( fullfilename, "%s%s", rsapppath, filename );
	if ( RsFileExists ( fullfilename ) ) return 0;
	if ( BglFileLoaded ( fullfilename ) ) return 0;
	return -1;
}

static void RsOverlayAddName ( DArray <char *> *result, const char *name )
{
	for ( int i = 0; i < result->Size (); ++i )
		if ( result->ValidIndex ( i ) && strcmp ( result->GetData ( i ), name ) == 0 )
			return;
	char *copy = new char [strlen(name) + 1];
	strcpy ( copy, name );
	result->PutData ( copy );
}

// Adds the files under 'path' (game-relative, e.g. "data/gateways/") whose name
// contains 'filter' from every overlay. Folder overlays list one directory level.
static void RsOverlayList ( DArray <char *> *result, const char *path, const char *filter )
{
	if ( !result ) return;
	const char *dir = path ? path : "";

	for ( int i = 0; i < rsoverlays.Size (); ++i ) {
		RsOverlay *ov = rsoverlays.GetData ( i );

		if ( ov->isarchive ) {
			DArray <char *> *files = BglListFiles ( ov->prefix, (char *) dir, (char *) ( filter ? filter : "" ) );
			size_t prefixlen = strlen ( ov->prefix );
			for ( int j = 0; j < files->Size (); ++j )
				if ( files->ValidIndex ( j ) )
					RsOverlayAddName ( result, files->GetData ( j ) + prefixlen );
			delete files;			// entries point into bungle's own keys
		}
		else {
			char full [SIZE_RSFILENAME];
			if ( strlen ( ov->path ) + strlen ( dir ) + 4 >= sizeof(full) ) continue;
			sprintf ( full, "%s%s", ov->path, dir );
#ifdef WIN32
			char search [SIZE_RSFILENAME + 4];
			sprintf ( search, "%s*.*", full );
			_finddata_t thisfile;
			intptr_t h = _findfirst ( search, &thisfile );
			if ( h != -1 ) {
				do {
					if ( thisfile.attrib & _A_SUBDIR ) continue;
					if ( filter && !strstr ( thisfile.name, filter ) ) continue;
					char name [SIZE_RSFILENAME];
					if ( strlen ( dir ) + strlen ( thisfile.name ) + 1 >= sizeof(name) ) continue;
					sprintf ( name, "%s%s", dir, thisfile.name );
					RsOverlayAddName ( result, name );
				} while ( _findnext ( h, &thisfile ) == 0 );
				_findclose ( h );
			}
#else
			DIR *d = opendir ( full );
			if ( d ) {
				struct dirent *entry;
				while ( ( entry = readdir ( d ) ) != NULL ) {
					if ( entry->d_name [0] == '.' ) continue;
					if ( filter && !strstr ( entry->d_name, filter ) ) continue;
					char name [SIZE_RSFILENAME];
					if ( strlen ( dir ) + strlen ( entry->d_name ) + 1 >= sizeof(name) ) continue;
					sprintf ( name, "%s%s", dir, entry->d_name );
					char check [SIZE_RSFILENAME * 2];
					sprintf ( check, "%s%s", ov->path, name );
					if ( RsOverlayIsDirectory ( check ) ) continue;
					RsOverlayAddName ( result, name );
				}
				closedir ( d );
			}
#endif
		}
	}
}
