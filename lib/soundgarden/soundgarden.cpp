
/*

  Platform independant Soundgarden functions

  */


#include "soundgarden.h"
#include "sgplaylist.h"
#include "tosser.h"
#include "redshirt.h"
#include "eclipse.h"

#include "mmgr.h"


static LList <SgPlaylist *> playlists;
static char currentplaylist [SIZE_SGPLAYLIST_NAME];
static char currentsong [1024];

static char requestedplaylist [SIZE_SGPLAYLIST_NAME];
static int requestedtime;

static int songindex;

// ReImagined (A9)
static bool shuffle = false;
static int  retrytime = 0;                    // EclGetAccurateTime() before which no new track is attempted

#define SG_CUSTOM_PREFIX "custom:"            // song names "custom:<path>" are plain files on disk, not in the .dat archives

static char *SgResolveSong ( char *songtitle )
{
    if ( strncmp ( songtitle, SG_CUSTOM_PREFIX, 7 ) == 0 )
        return songtitle + 7;
    return RsArchiveFileOpen ( songtitle );
}

// Starts playing song 'index' of the current playlist. Returns false if there was nothing to play.
static bool SgPlaylist_StartSong ( SgPlaylist *playlist, int index )
{
    char *songtitle = playlist->songs.GetData(index);
    if ( !songtitle ) return false;

    songindex = index;
    strncpy ( currentsong, songtitle, sizeof(currentsong) - 1 );
    currentsong [sizeof(currentsong) - 1] = '\0';

    SgPlayMod ( SgResolveSong ( songtitle ) );

    if ( !SgIsModPlaying () )                 // file missing or undecodable: try the next one in a moment
        retrytime = (int) EclGetAccurateTime () + 1000;

    return true;
}

// Index of the next song in rotation after 'from' (direction +1/-1), or -1 if all are disabled.
static int SgPlaylist_FindEnabled ( SgPlaylist *playlist, int from, int direction )
{
    int n = playlist->NumSongs ();
    for ( int i = 1; i <= n; ++i ) {
        int candidate = ( ( from + direction * i ) % n + n ) % n;
        if ( playlist->IsSongEnabled ( candidate ) ) return candidate;
    }
    return -1;
}


void SgPlaylist_Initialise ()
{

    sprintf ( currentplaylist, "None" );
    sprintf ( currentsong, "None" );
    sprintf ( requestedplaylist, "None" );
    requestedtime = -1;
    songindex = -1;

}

void SgPlaylist_Shutdown ()
{

    while ( playlists.GetData (0) ) {

        SgPlaylist *playlist = playlists.GetData (0);
        playlists.RemoveData (0);
        delete playlist;

    }

    playlists.Empty ();

}

void SgPlaylist_Create ( char *pname )
{

    SgPlaylist *playlist = new SgPlaylist ();
    playlist->SetName ( pname );
    playlists.PutData ( playlist );

}

SgPlaylist *SgPlaylist_GetPlaylist ( char *pname )
{

    for ( int i = 0; i < playlists.Size (); ++i ) 
        if ( playlists.GetData (i) )            
            if ( strcmp ( playlists.GetData (i)->name, pname ) == 0 )
                return playlists.GetData(i);

    return NULL;

}

void SgPlaylist_AddSong ( char *pname, char *songname )
{

    SgPlaylist *playlist = SgPlaylist_GetPlaylist(pname);

    if ( playlist ) 
        playlist->AddSong (songname);

    else
        printf ( "SgPlaylist_AddSong : Failed because playlist %s does not exist\n", pname );

}

void SgPlaylist_Play ( char *pname )
{

    if ( strcmp ( currentplaylist, "None" ) == 0 ) {

        // Nothing is currently playing
        // Start the new playlist immediately

        strcpy ( currentplaylist, pname );
//        SgSetModVolume ( 100 );
        songindex = -1;
        SgPlaylist_NextSong ();

    }
    else if ( strcmp ( currentplaylist, pname ) != 0 ) {

        // Something is currently playing
        // Fade it out slowly before changing

        if ( strcmp ( requestedplaylist, "None" ) == 0 )
            requestedtime = (int)EclGetAccurateTime ();

        strcpy ( requestedplaylist, pname );
            
    }

}

void SgPlaylist_Stop ()
{

    SgStopMod ();
    sprintf ( currentplaylist, "None" );
    sprintf ( currentsong, "None" );
    sprintf ( requestedplaylist, "None" );
    requestedtime = -1;
    songindex = -1;

}

void SgPlaylist_NextSong ()
{

    SgPlaylist *playlist = SgPlaylist_GetPlaylist(currentplaylist);

    if ( playlist ) {

        // ReImagined (A9): skip disabled tracks, honour shuffle
        if ( shuffle && playlist->NumEnabledSongs () > 1 ) {
            SgPlaylist_RandomSong ();
            return;
        }

        int next = SgPlaylist_FindEnabled ( playlist, songindex, +1 );
        if ( next < 0 ) {
            SgStopMod ();
            sprintf ( currentsong, "None" );
            retrytime = (int) EclGetAccurateTime () + 1000;
            return;
        }
        SgPlaylist_StartSong ( playlist, next );

    }
    else
        printf ( "SgPlaylist_NextSong : Failed because playlist %s does not exist\n", currentplaylist );


}

void SgPlaylist_RandomSong ()
{

    SgPlaylist *playlist = SgPlaylist_GetPlaylist(currentplaylist);

    if ( playlist ) {

        // ReImagined (A9): only pick enabled tracks, and not the one just played
        int n = playlist->NumSongs ();
        int enabledcount = playlist->NumEnabledSongs ();
        if ( enabledcount == 0 ) {
            SgStopMod ();
            sprintf ( currentsong, "None" );
            retrytime = (int) EclGetAccurateTime () + 1000;
            return;
        }
        int pick = -1;
        for ( int tries = 0; tries < 64 && pick < 0; ++tries ) {
            int candidate = (int)( ( (float) rand () / ( (float) RAND_MAX + 1.0f ) ) * n );
            if ( candidate >= n ) candidate = n - 1;
            if ( !playlist->IsSongEnabled ( candidate ) ) continue;
            if ( enabledcount > 1 && candidate == songindex ) continue;
            pick = candidate;
        }
        if ( pick < 0 ) pick = SgPlaylist_FindEnabled ( playlist, songindex, +1 );
        SgPlaylist_StartSong ( playlist, pick );

    }
    else
        printf ( "SgPlaylist_RandomSong : Failed because playlist %s does not exist\n", currentplaylist );

}

// ReImagined (A9): playlist manager API -------------------------------------

void SgPlaylist_Clear ( char *pname )
{
    SgPlaylist *playlist = SgPlaylist_GetPlaylist ( pname );
    if ( playlist ) playlist->Clear ();
}

int SgPlaylist_NumSongs ( char *pname )
{
    SgPlaylist *playlist = SgPlaylist_GetPlaylist ( pname );
    return playlist ? playlist->NumSongs () : 0;
}

char *SgPlaylist_GetSong ( char *pname, int index )
{
    SgPlaylist *playlist = SgPlaylist_GetPlaylist ( pname );
    if ( !playlist || index < 0 || index >= playlist->NumSongs () ) return NULL;
    return playlist->songs.GetData ( index );
}

bool SgPlaylist_IsSongEnabled ( char *pname, int index )
{
    SgPlaylist *playlist = SgPlaylist_GetPlaylist ( pname );
    return playlist && playlist->IsSongEnabled ( index );
}

void SgPlaylist_SetSongEnabled ( char *pname, int index, bool enable )
{
    SgPlaylist *playlist = SgPlaylist_GetPlaylist ( pname );
    if ( playlist ) playlist->SetSongEnabled ( index, enable );
}

void SgPlaylist_SetShuffle ( bool enable ) { shuffle = enable; }
bool SgPlaylist_GetShuffle () { return shuffle; }

bool SgPlaylist_IsActive () { return strcmp ( currentplaylist, "None" ) != 0; }
char *SgPlaylist_GetCurrentSong () { return currentsong; }
int  SgPlaylist_GetCurrentIndex () { return songindex; }

void SgPlaylist_PlayIndex ( int index )
{
    // Plays one specific song of the "main" playlist (or whichever is current) right now
    char *pname = SgPlaylist_IsActive () ? currentplaylist : (char *) "main";
    SgPlaylist *playlist = SgPlaylist_GetPlaylist ( pname );
    if ( !playlist || index < 0 || index >= playlist->NumSongs () ) return;

    if ( !SgPlaylist_IsActive () ) strcpy ( currentplaylist, pname );
    strcpy ( requestedplaylist, "None" );
    requestedtime = -1;
    retrytime = 0;
    SgSetModVolume ( 20 );
    SgPlaylist_StartSong ( playlist, index );
}

void SgPlaylist_PreviousSong ()
{
    SgPlaylist *playlist = SgPlaylist_GetPlaylist ( currentplaylist );
    if ( !playlist ) return;
    int prev = SgPlaylist_FindEnabled ( playlist, songindex, -1 );
    if ( prev >= 0 ) {
        retrytime = 0;
        SgPlaylist_StartSong ( playlist, prev );
    }
}

void SgUpdate ()
{

    // Are we fading out the current playlist?

    if ( strcmp ( requestedplaylist, "None" ) != 0 ) {

        int timediff = (int)EclGetAccurateTime () - requestedtime;
        int volume = 20 - (int)(20 * ((float) timediff / (float) 4000));

        if ( volume <= 0 ) {
            SgStopMod ();
            strcpy ( currentplaylist, requestedplaylist );
            strcpy ( requestedplaylist, "None" );
            requestedtime = -1;
            songindex = -1;
            SgSetModVolume ( 20 );
            SgPlaylist_NextSong ();
        }
        else {
            SgSetModVolume ( volume );
        }

    }
    else {

        // Playing a playlist as usual
        // Has the current mod finished?

        if ( strcmp ( currentplaylist, "None" ) != 0 )
            if ( SgModFinished () && (int) EclGetAccurateTime () >= retrytime )     // ReImagined: retry throttle
                SgPlaylist_NextSong ();

    }

}
