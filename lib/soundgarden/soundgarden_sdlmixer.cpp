/*
	Sound garden sound library
	SDL_mixer support
  */

// Now used instead of soundgarden_win32
//#ifndef WIN32
#ifdef USE_SDL

#include <stdio.h>
//#include <stdarg.h>

#ifndef WIN32
#include <unistd.h>
#endif // WIN32

#include <SDL_mixer.h>   // ReImagined: SDL2_mixer (was SDL_mixer 1.2)
#include <SDL.h>

#include "tosser.h"
#include "soundgarden.h"

// ReImagined: Uplink's soundtrack ships as MikMod ".uni" modules (format "UN05"),
// which no SDL2_mixer backend (libxmp, libmodplug) can read. The Dev CD solved this
// with a patched SDL_mixer 1.2. We instead render .uni files with libmikmod's
// software mixer and feed SDL2_mixer through Mix_HookMusic. Every other format
// (mod/xm/it/s3m/ogg/mp3/flac) goes through SDL2_mixer's normal music path.
#ifdef SG_HAVE_MIKMOD
#include <mikmod.h>
#include <string.h>
#include <ctype.h>

static MODULE *mikmodModule = NULL;
static bool    mikmodReady  = false;
static bool    mikmodPaused = false;                   // ReImagined: A9 pause support

static void SgMikModHook ( void *udata, Uint8 *stream, int len )
{
  if ( mikmodModule && !mikmodPaused && Player_Active () )
    VC_WriteBytes ( (SBYTE *) stream, len );
  else
    memset ( stream, 0, len );
}

static bool SgMikModInit ()
{
  if ( mikmodReady ) return true;
  int frequency = 22050, channels = 2;
  Uint16 format = AUDIO_S16SYS;
  if ( !Mix_QuerySpec ( &frequency, &format, &channels ) ) return false;
  if ( format != AUDIO_S16SYS ) return false;          // VC_WriteBytes renders 16-bit native

  MikMod_RegisterDriver ( &drv_nos );                  // "no sound" driver: we pull samples ourselves
  MikMod_RegisterAllLoaders ();
  md_mixfreq = (UWORD) frequency;
  md_mode    = DMODE_16BITS | DMODE_SOFT_MUSIC | DMODE_INTERP | ( channels == 2 ? DMODE_STEREO : 0 );
  if ( MikMod_Init ( (CHAR *) "" ) ) {
    printf ( "SoundGarden: MikMod_Init failed: %s\n", MikMod_strerror ( MikMod_errno ) );
    return false;
  }
  mikmodReady = true;
  return true;
}

static bool SgIsUniFile ( const char *filename )
{
  size_t n = strlen ( filename );
  return n > 4 && filename[n-4] == '.' && tolower ( filename[n-3] ) == 'u' &&
         tolower ( filename[n-2] ) == 'n' && tolower ( filename[n-1] ) == 'i';
}
#endif // SG_HAVE_MIKMOD

#include "mmgr.h"

static Mix_Music *currentmod = NULL;
static BTree <Mix_Chunk *> cache;					// Stores sounds already loaded

//static pthread_t mikmod_update_thread;
//static bool sg_thread_termination_requested = false;

//static void SgDebugPrintf( const char *fmt, ... );
static void * SgUpdateMikModThread( void *arg );

static void SgPrintActualSoundSettings();
static void SgPrintSDLMixerVersionInfo();
static void SgSetProcessPriority();

static int playerVolume = SDL_MIX_MAXVOLUME / 2;

// ReImagined (A9): user-facing volume sliders, 0-100 each. They multiply the
// original levels (playerVolume = internal fade level, chunk volume = effects),
// so 100 sounds exactly like the Dev CD.
static int musicGain  = 100;
static int sfxGain    = 100;
static bool musicPaused = false;

static bool SgInitialised = false;

//#define _DEBUG

#ifdef _DEBUG
#define SgDebugPrintf(format,...) printf(format,__VA_ARGS__)
#else
#define SgDebugPrintf(format,...)
#endif

/*
static void SgDebugPrintf( const char *fmt, ... )
{
#ifdef _DEBUG
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt,ap);
    va_end(ap);
#endif
}
*/

void SgInitialise ()
{
  /* Initialise the SoundGarden library */

  SgPrintSDLMixerVersionInfo();

#ifdef _DEBUG
  if (SDL_Init(SDL_INIT_AUDIO|SDL_INIT_NOPARACHUTE) == -1) {
#else
  if (SDL_Init(SDL_INIT_AUDIO) == -1) {
#endif
    printf("SDL_Init error: %s\n", SDL_GetError());
    return;
  }

  // ReImagined (D4): CD-quality output (the Dev CD used 22.05 kHz) and decoders for
  // custom music (ogg/mp3/flac/mod...). Mix_Init only reports what loaded; a missing
  // decoder just means that file type can't be played.
  Mix_Init ( MIX_INIT_OGG | MIX_INIT_MP3 | MIX_INIT_FLAC | MIX_INIT_MOD );

  int fragmentSize = 1024;

  if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, fragmentSize)==-1) {
    printf("Mix_OpenAudio error: %s\n", Mix_GetError());
    return;
  }

  /* Allocate an appropriate number of mixing channels */
  Mix_AllocateChannels(16);
  
  /* Reserve the first channel for music effects */
  Mix_ReserveChannels(1);

  SgPrintActualSoundSettings();  
  
  SgSetProcessPriority();

  SgInitialised = true;
};

static void SgSetProcessPriority()
{
}

static void SgPrintSDLMixerVersionInfo()
{
  SDL_version compile_version;
  const SDL_version *link_version;

  SDL_MIXER_VERSION(&compile_version);
  printf("Compiled with SDL_mixer version: %d.%d.%d\n", 
	 compile_version.major,
	 compile_version.minor,
	 compile_version.patch);
  link_version=Mix_Linked_Version();
  printf("Running with SDL_mixer version: %d.%d.%d\n", 
	 link_version->major,
	 link_version->minor,
	 link_version->patch);
}

static void SgPrintActualSoundSettings()
{
  if (!SgInitialised)
    return;

  // get and print the audio format in use
  int numtimesopened, frequency, channels;
  Uint16 format;
  numtimesopened=Mix_QuerySpec(&frequency, &format, &channels);
  if(!numtimesopened) {
    SgDebugPrintf("Mix_QuerySpec: %s\n",Mix_GetError());
  }
  else {
    const char *format_str="Unknown";
    switch(format) {
    case AUDIO_U8: format_str="U8"; break;
    case AUDIO_S8: format_str="S8"; break;
    case AUDIO_U16LSB: format_str="U16LSB"; break;
    case AUDIO_S16LSB: format_str="S16LSB"; break;
    case AUDIO_U16MSB: format_str="U16MSB"; break;
    case AUDIO_S16MSB: format_str="S16MSB"; break;
    }
    printf("SDL_Mixer audio configuration: opened %d times, %dHz (%s) %d channels\n", 
	   numtimesopened, frequency, format_str, channels);
  }
}


void SgShutdown()
{
  if (!SgInitialised)
    return;

  SgStopMod();

  Mix_HaltChannel(-1); /* Stop playback on all channels */
#ifdef SG_HAVE_MIKMOD
  if ( mikmodReady ) { MikMod_Exit (); mikmodReady = false; }
#endif
  Mix_CloseAudio();
}

void SgPlaySound ( char *fullfilename, char *id, bool synchronised )
{
  if (!SgInitialised)
    return;

  Mix_Chunk *sample = NULL;
  char *sampleid = id ? id : fullfilename;

  if ( cache.LookupTree ( sampleid ) ) {

    // Sound sample already loaded into memory - start it playing
		
    sample = cache.GetData ( sampleid );
		
    if ( !sample ) {

      SgDebugPrintf ( "SoundGarden WARNING : Failed to load sound file from cache : %s\n", fullfilename );
      cache.RemoveData ( sampleid );
      return;

    }

  }
  else {

    // Load sample and place into cache

    sample = Mix_LoadWAV( fullfilename );
    if ( !sample ) {
      SgDebugPrintf ( "SoundGarden WARNING : Failed to load sound file %s\n (%s)", fullfilename, Mix_GetError() );
      return;
    }

    cache.PutData ( sampleid, sample );

  }

  Mix_VolumeChunk(sample, ( MIX_MAX_VOLUME / 4 ) * sfxGain / 100 );    // ReImagined: effects slider
  if ( Mix_PlayChannel(-1 /* First free unreserved channel */, sample, 0 /* number of loops */) == -1 ) {
    SgDebugPrintf("SoundGarden WARNING : Failed to play sound file %s\n (%s)\n", 
      fullfilename, Mix_GetError());
  }
}

static int musicVol()
{
	//return (int) ( playerVolume / 20.0 * ( MIX_MAX_VOLUME / 4.0 ) );
	return (int) ( playerVolume / 20.0 * ( MIX_MAX_VOLUME / 1.5 ) * musicGain / 100.0 );   // ReImagined: music slider
}

void SgPlayMod ( char *fullfilename )
{

  if (!SgInitialised)
    return;

  SgStopMod ();
  musicPaused = false;                                 // ReImagined: a new track always starts playing
#ifdef SG_HAVE_MIKMOD
  mikmodPaused = false;
#endif

#ifdef SG_HAVE_MIKMOD
  if ( SgIsUniFile ( fullfilename ) && SgMikModInit () ) {
    mikmodModule = Player_Load ( fullfilename, 64, 0 );
    if ( !mikmodModule ) {
      SgDebugPrintf ( "SoundGarden WARNING : MikMod failed to load %s (%s)\n", fullfilename, MikMod_strerror ( MikMod_errno ) );
      return;
    }
    mikmodModule->wrap = 1;                            // loop, like Mix_PlayMusic(..., -1)
    mikmodModule->loop = 1;
    Player_Start ( mikmodModule );
    Player_SetVolume ( (SWORD) ( musicVol () * 128 / MIX_MAX_VOLUME ) );
    Mix_HookMusic ( SgMikModHook, NULL );
    return;
  }
#endif

  currentmod=Mix_LoadMUS(fullfilename);

  /* didn't work -> exit with errormsg. */

  if(currentmod==NULL){
    SgDebugPrintf("SoundGarden WARNING : Failed to load music file %s\n (%s)\n", 
      fullfilename, Mix_GetError());
    return;
  }

  /*  start playing the module: */
        
  Mix_VolumeMusic(musicVol());
	
  //Mix_PlayMusic(currentmod, 0 /* loops */);
  if ( Mix_PlayMusic(currentmod, -1 /* loops */) == -1 ) {
    SgDebugPrintf("SoundGarden WARNING : Failed to play music file %s\n (%s)\n", 
      fullfilename, Mix_GetError());
    return;
  }
        
  SgDebugPrintf ( "SoundGarden Playing Music : %s\n", fullfilename );

}

void SgSetModVolume ( int newvolume )
{
  if (!SgInitialised)
    return;

  SgDebugPrintf ( "SoundGarden Music Volume: %d\n", newvolume );
    
  playerVolume = newvolume;
  Mix_VolumeMusic( musicVol() );
#ifdef SG_HAVE_MIKMOD
  if ( mikmodModule ) Player_SetVolume ( (SWORD) ( musicVol () * 128 / MIX_MAX_VOLUME ) );
#endif
}

void SgStopMod ()
{
  if (!SgInitialised)
    return;

#ifdef SG_HAVE_MIKMOD
  if ( mikmodModule ) {
    Mix_HookMusic ( NULL, NULL );
    Player_Stop ();
    Player_Free ( mikmodModule );
    mikmodModule = NULL;
  }
#endif

  if (currentmod) {
    Mix_HaltMusic();
    Mix_FreeMusic(currentmod);  /* and free the module */
    currentmod = NULL;
  }
}

// ReImagined (A9) ---------------------------------------------------------

void SgSetMusicGain ( int percent )
{
  if ( percent < 0 ) percent = 0;
  if ( percent > 100 ) percent = 100;
  musicGain = percent;
  if (!SgInitialised) return;
  Mix_VolumeMusic( musicVol() );
#ifdef SG_HAVE_MIKMOD
  if ( mikmodModule ) Player_SetVolume ( (SWORD) ( musicVol () * 128 / MIX_MAX_VOLUME ) );
#endif
}

int SgGetMusicGain () { return musicGain; }

void SgSetSfxGain ( int percent )
{
  if ( percent < 0 ) percent = 0;
  if ( percent > 100 ) percent = 100;
  sfxGain = percent;
}

int SgGetSfxGain () { return sfxGain; }

void SgPauseMod ( bool pause )
{
  if (!SgInitialised) return;
  if ( pause == musicPaused ) return;

#ifdef SG_HAVE_MIKMOD
  if ( mikmodModule ) {
    mikmodPaused = pause;                              // the hook outputs silence while paused
    Player_TogglePause ();
    musicPaused = pause;
    return;
  }
#endif
  if ( currentmod ) {
    if ( pause ) Mix_PauseMusic (); else Mix_ResumeMusic ();
    musicPaused = pause;
  }
}

bool SgIsModPaused () { return musicPaused; }

bool SgIsModPlaying ()
{
  if (!SgInitialised) return false;
#ifdef SG_HAVE_MIKMOD
  if ( mikmodModule ) return true;
#endif
  return currentmod != NULL;
}

bool SgModFinished ()
{
  if (!SgInitialised)
    return false;

#ifdef SG_HAVE_MIKMOD
  if ( mikmodModule ) return !Player_Active ();
#endif
  return !currentmod || !Mix_PlayingMusic ();
}

#endif
//#endif

