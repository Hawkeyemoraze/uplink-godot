// ReImagined: per-user data location and one-time migration (F0-2).
// See userpaths.h for the rules.

#include "reimagined/platform/userpaths.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#ifdef WIN32
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#endif

namespace fs = std::filesystem;

// Leave room in SIZE_APP_PATH (256) buffers for "usersold/" + "<handle>.usr".
static const size_t RI_MAX_USERDIR = 180;

static char riCrashReportDir [260] = "";

#ifdef WIN32
static const char RI_SEP = '\\';
#else
static const char RI_SEP = '/';
#endif

// ----------------------------------------------------------------------------
// Small helpers

static std::string WithTrailingSep ( std::string s )
{
	if ( !s.empty () && s.back () != '/' && s.back () != '\\' )
		s += RI_SEP;
	return s;
}

static bool CopyOut ( const std::string &s, char *out, size_t outsize )
{
	if ( s.empty () || s.size () >= outsize || s.size () > RI_MAX_USERDIR ) {
		printf ( "ReImagined: user data path too long or empty, ignoring: %s\n", s.c_str () );
		return false;
	}
	memcpy ( out, s.c_str (), s.size () + 1 );
	return true;
}

static bool IsDir ( const std::string &p )
{
	std::error_code ec;
	return !p.empty () && fs::is_directory ( fs::path ( p ), ec );
}

static bool SamePlace ( const std::string &a, const std::string &b )
{
	std::error_code ec;
	if ( fs::equivalent ( fs::path ( a ), fs::path ( b ), ec ) ) return true;
	return false;
}

#ifdef WIN32

// Converts a wide path to the narrow (ANSI code page) form the game's char* file
// calls use. Fails if a character can't be represented, instead of silently
// writing to a different folder.
static bool WideToNarrowPath ( const wchar_t *wide, std::string &out )
{
	UINT acp = GetACP ();
	BOOL usedDefault = FALSE;
	BOOL *pUsedDefault = ( acp == CP_UTF8 ) ? NULL : &usedDefault;
	DWORD flags = ( acp == CP_UTF8 ) ? 0 : WC_NO_BEST_FIT_CHARS;

	int len = WideCharToMultiByte ( CP_ACP, flags, wide, -1, NULL, 0, NULL, pUsedDefault );
	if ( len <= 0 || usedDefault ) return false;

	std::vector<char> buf ( len );
	usedDefault = FALSE;
	if ( WideCharToMultiByte ( CP_ACP, flags, wide, -1, buf.data (), len, NULL, pUsedDefault ) <= 0 || usedDefault )
		return false;

	out.assign ( buf.data () );
	return true;
}

// %APPDATA% (roaming), as a narrow path the game can open.
static bool GetRoamingAppData ( std::string &out )
{
	std::wstring wide;

	PWSTR known = NULL;
	if ( SUCCEEDED ( SHGetKnownFolderPath ( FOLDERID_RoamingAppData, KF_FLAG_CREATE, NULL, &known ) ) && known ) {
		wide = known;
	}
	if ( known ) CoTaskMemFree ( known );

	if ( wide.empty () ) {
		const wchar_t *env = _wgetenv ( L"APPDATA" );
		if ( env ) wide = env;
	}
	if ( wide.empty () ) return false;

	if ( WideToNarrowPath ( wide.c_str (), out ) ) return true;

	// User name with characters outside the code page: try the 8.3 short path.
	wchar_t shortPath [MAX_PATH];
	DWORD n = GetShortPathNameW ( wide.c_str (), shortPath, MAX_PATH );
	if ( n > 0 && n < MAX_PATH && WideToNarrowPath ( shortPath, out ) ) return true;

	printf ( "ReImagined: %%APPDATA%% can't be expressed in the current code page\n" );
	return false;
}

#endif // WIN32

// ----------------------------------------------------------------------------

bool RiMakeDirectories ( const char *dir )
{
	if ( !dir || !dir[0] ) return false;
	std::error_code ec;
	fs::create_directories ( fs::path ( dir ), ec );
	return IsDir ( dir );
}

bool RiResolveUserDataDir ( const char *apppath, char *out, size_t outsize )
{
	if ( !out || outsize == 0 ) return false;
	out[0] = '\0';

	// 1. Explicit override

	const char *env = getenv ( "UPLINK_USER_DIR" );
	if ( env && env[0] ) {
		std::string dir = WithTrailingSep ( env );
		if ( RiMakeDirectories ( dir.c_str () ) && CopyOut ( dir, out, outsize ) ) {
			printf ( "ReImagined: user data folder from UPLINK_USER_DIR: %s\n", out );
			return true;
		}
		printf ( "ReImagined: UPLINK_USER_DIR=%s is not usable, ignoring\n", env );
	}

	// 2. Portable install: keep the original <exe dir>/users/

	if ( apppath ) {
		std::string marker = std::string ( apppath ) + "portable.txt";
		std::error_code ec;
		if ( fs::exists ( fs::path ( marker ), ec ) ) {
			printf ( "ReImagined: portable.txt found, keeping user data next to the exe\n" );
			return false;
		}
	}

	// 3. Platform default

	std::string dir;

#ifdef WIN32
	std::string appdata;
	if ( GetRoamingAppData ( appdata ) )
		dir = WithTrailingSep ( appdata ) + "UplinkReImagined\\";
#else
	const char *xdg = getenv ( "XDG_DATA_HOME" );
	const char *home = getenv ( "HOME" );
	if ( xdg && xdg[0] == '/' )                      // XDG spec: relative values are invalid
		dir = WithTrailingSep ( xdg ) + "uplink-reimagined/";
	else if ( home && home[0] )
		dir = WithTrailingSep ( home ) + ".local/share/uplink-reimagined/";
#endif

	if ( dir.empty () ) return false;

	if ( !RiMakeDirectories ( dir.c_str () ) ) {
		printf ( "ReImagined: could not create %s\n", dir.c_str () );
		return false;
	}

	return CopyOut ( dir, out, outsize );
}

// ----------------------------------------------------------------------------
// Migration

struct RiMigrationLog
{
	std::string text;
	int copied = 0;
	int skipped = 0;
	int failed = 0;
};

static bool WantFile ( const std::string &name, bool allowOptions )
{
	if ( allowOptions && name == "options" ) return true;
	size_t n = name.size ();
	if ( n > 4 ) {
		std::string ext = name.substr ( n - 4 );
		for ( char &c : ext ) if ( c >= 'A' && c <= 'Z' ) c = c - 'A' + 'a';
		if ( ext == ".usr" || ext == ".tmp" ) return true;
	}
	return false;
}

// Copies the wanted files of srcDir (not recursive) into dstDir.
// Copy goes to a temporary name first, then is renamed, so an interrupted copy
// never looks like a real save. Existing destination files are left alone.
static void CopyFolder ( const std::string &srcDir, const std::string &dstDir, bool allowOptions, RiMigrationLog &log )
{
	if ( !IsDir ( srcDir ) ) return;
	if ( IsDir ( dstDir ) && SamePlace ( srcDir, dstDir ) ) return;

	std::error_code ec;
	fs::directory_iterator it ( fs::path ( srcDir ), ec ), end;
	if ( ec ) {
		log.text += "  could not read " + srcDir + "\n";
		++log.failed;
		return;
	}

	for ( ; it != end; it.increment ( ec ) ) {
		if ( ec ) { ++log.failed; break; }

		std::error_code fec;
		if ( !it->is_regular_file ( fec ) ) continue;

		std::string name = it->path ().filename ().string ();
		if ( !WantFile ( name, allowOptions ) ) continue;

		if ( !RiMakeDirectories ( dstDir.c_str () ) ) {
			log.text += "  could not create " + dstDir + "\n";
			++log.failed;
			return;
		}

		fs::path dst = fs::path ( dstDir ) / name;
		fs::path tmp = fs::path ( dstDir ) / ( name + ".migrating" );

		if ( fs::exists ( dst, fec ) ) {
			log.text += "  kept existing " + dst.string () + " (not overwritten)\n";
			++log.skipped;
			continue;
		}

		fs::copy_file ( it->path (), tmp, fs::copy_options::overwrite_existing, fec );
		bool ok = !fec;
		if ( ok ) {
			std::error_code sec1, sec2;
			ok = fs::file_size ( it->path (), sec1 ) == fs::file_size ( tmp, sec2 ) && !sec1 && !sec2;
		}
		if ( ok ) {
			fs::rename ( tmp, dst, fec );
			ok = !fec;
		}
		if ( !ok ) {
			std::error_code rec;
			fs::remove ( tmp, rec );                 // only ever our own temporary copy
			log.text += "  FAILED to copy " + it->path ().string () + "\n";
			++log.failed;
			continue;
		}

		log.text += "  copied " + it->path ().string () + "\n";
		++log.copied;
	}
}

int RiMigrateLegacyUserData ( const char *apppath, const char *userdir )
{
	if ( !userdir || !userdir[0] ) return 0;

	std::string dst = WithTrailingSep ( userdir );
	std::string markerPath = dst + "migration.txt";

	std::error_code ec;
	if ( fs::exists ( fs::path ( markerPath ), ec ) ) return 0;

	// Old locations, as (users folder, retired-agents folder), newest first.

	std::vector< std::pair<std::string, std::string> > sources;

#ifdef WIN32
	if ( apppath && apppath[0] ) {
		std::string app = WithTrailingSep ( apppath );

		// Old 32-bit, unmanifested Uplink builds in Program Files had their writes
		// silently redirected to %LOCALAPPDATA%\VirtualStore\<path>. Those are the
		// real saves if they exist.
		const char *local = getenv ( "LOCALAPPDATA" );
		if ( local && local[0] && app.size () > 2 && app[1] == ':' ) {
			std::string vs = WithTrailingSep ( local ) + "VirtualStore" + app.substr ( 2 );
			sources.push_back ( { vs + "users\\", vs + "usersold\\" } );
		}

		sources.push_back ( { app + "users\\", app + "usersold\\" } );
	}
#else
	const char *home = getenv ( "HOME" );
	if ( home && home[0] ) {
		std::string old = WithTrailingSep ( home ) + ".uplink/";
		sources.push_back ( { old, old + "usersold/" } );
	}
	if ( apppath && apppath[0] ) {
		std::string app = WithTrailingSep ( apppath );
		sources.push_back ( { app + "users/", app + "usersold/" } );
	}
#endif

	RiMigrationLog log;

	for ( size_t i = 0; i < sources.size (); ++i ) {
		const std::string &users = sources[i].first;
		const std::string &retired = sources[i].second;
		if ( !IsDir ( users ) && !IsDir ( retired ) ) continue;
		if ( IsDir ( users ) && SamePlace ( users, dst ) ) continue;   // portable / override pointing at it

		log.text += "From " + users + ":\n";
		CopyFolder ( users, dst, true, log );
		CopyFolder ( retired, dst + "usersold" + RI_SEP, false, log );
	}

	if ( log.copied || log.skipped || log.failed )
		printf ( "ReImagined: user data migration into %s\n%s", dst.c_str (), log.text.c_str () );

	if ( log.failed ) {
		// No marker: try again next start (already-copied files are skipped).
		printf ( "ReImagined: %d file(s) could not be copied; will retry next start\n", log.failed );
		return log.copied;
	}

	FILE *marker = fopen ( markerPath.c_str (), "w" );
	if ( marker ) {
		time_t now = time ( NULL );
		char when [64] = "";
		strftime ( when, sizeof ( when ), "%Y-%m-%d %H:%M:%S", localtime ( &now ) );
		fprintf ( marker, "Uplink ReImagined user data migration, %s\n\n", when );
		if ( log.copied || log.skipped ) {
			fprintf ( marker, "%s\n", log.text.c_str () );
			fprintf ( marker, "The original files were left where they were. Once you have checked that\n"
			                  "your agents load, you can delete the old folders yourself.\n" );
		}
		else {
			fprintf ( marker, "No saves from an older Uplink were found.\n" );
		}
		fprintf ( marker, "\nDelete this file to run the migration again (existing files are never overwritten).\n" );
		fclose ( marker );
	}

	return log.copied;
}

// ----------------------------------------------------------------------------

void RiSetCrashReportDir ( const char *dir )
{
	if ( !dir || strlen ( dir ) >= sizeof ( riCrashReportDir ) ) {
		riCrashReportDir[0] = '\0';
		return;
	}
	memcpy ( riCrashReportDir, dir, strlen ( dir ) + 1 );
}

const char *RiGetCrashReportDir ()
{
	return riCrashReportDir;
}
