
#include <stdio.h>

#include "sgplaylist.h"

#include "mmgr.h"



SgPlaylist::SgPlaylist ()
{

    sprintf ( name, "New playlist" );
            
}

SgPlaylist::~SgPlaylist ()
{

	Clear ();

}

void SgPlaylist::Clear ()
{

	for ( int i = 0; i < songs.Size (); ++i ) 
		if ( songs.GetData (i) )
			if ( strlen(songs.GetData (i)) != 0 )
				if ( strcmp(songs.GetData (i), "") != 0 )
					delete [] songs.GetData (i);

	songs.Empty ();
	enabled.Empty ();

}

// ReImagined (A9)
bool SgPlaylist::IsSongEnabled ( int index )
{

	if ( index < 0 || index >= enabled.Size () ) return false;
	return enabled.GetData ( index ) != 0;

}

void SgPlaylist::SetSongEnabled ( int index, bool enable )
{

	if ( index < 0 || index >= enabled.Size () ) return;
	enabled.RemoveData ( index );
	if ( index >= enabled.Size () ) enabled.PutData ( enable ? 1 : 0 );
	else                            enabled.PutDataAtIndex ( enable ? 1 : 0, index );

}

int SgPlaylist::NumEnabledSongs ()
{

	int n = 0;
	for ( int i = 0; i < enabled.Size (); ++i )
		if ( enabled.GetData ( i ) ) ++n;
	return n;

}


void SgPlaylist::SetName ( char *newname )
{

    strcpy ( name, newname );

}

void SgPlaylist::AddSong ( char *name )
{

    char *namecopy = new char [strlen(name)+1];
    strcpy ( namecopy, name );                                  // ReImagined: was sprintf(namecopy, name), unsafe with '%' in file names
    songs.PutData(namecopy);
    enabled.PutData(1);                                         // ReImagined (A9)

}

int SgPlaylist::NumSongs ()
{
    
    return songs.Size ();

}

char *SgPlaylist::GetRandomSong ()
{

  	int songindex = (int)( ( (float) rand () / (float) RAND_MAX ) * NumSongs () );
    return songs.GetData(songindex);

}

char *SgPlaylist::GetRandomSong ( char *oldsong )
{

    if ( !oldsong ) {

        return GetRandomSong ();

    }
    else if ( NumSongs () == 1 ) {

        return songs.GetData (0);

    }
    else {

        char *candidate = GetRandomSong ();
        while ( strcmp ( candidate, oldsong ) == 0 )
            candidate = GetRandomSong ();

        return candidate;

    }

}
