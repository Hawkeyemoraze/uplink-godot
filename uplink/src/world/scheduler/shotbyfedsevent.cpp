
#include <strstream>

#include "gucci.h"

#include "app/app.h"
#include "app/serialise.h"
#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/scheduler/shotbyfedsevent.h"
#include "world/generator/consequencegenerator.h"

#include "options/options.h"

#include "mmgr.h"


ShotByFedsEvent::ShotByFedsEvent ()
{

	reason = NULL;
	name = "";				// ReImagined: RiString

}

ShotByFedsEvent::~ShotByFedsEvent ()
{

	if ( reason ) delete [] reason;

}

void ShotByFedsEvent::SetName ( const char *newname )		// ReImagined: const
{

	name = newname;		// ReImagined: RiString, any length

}

void ShotByFedsEvent::SetReason ( char *newreason )
{

	if ( reason )
		delete [] reason;
	reason = new char [strlen(newreason)+1];
	UplinkSafeStrcpy ( reason, newreason );

}

void ShotByFedsEvent::Run ()
{

	Person *person = game->GetWorld ()->GetPerson ( name );
	UplinkAssert (person);

	person->SetStatus ( PERSON_STATUS_DEAD );

	ConsequenceGenerator::ShotByFeds ( person, reason );

}

char *ShotByFedsEvent::GetShortString ()
{

	size_t shortstringsize = strlen(name) + 32;
	char *shortstring = new char [shortstringsize];
	UplinkSnprintf ( shortstring, shortstringsize, "ShotByFeds for %s", name.c_str () );
	return shortstring;

}

char *ShotByFedsEvent::GetLongString ()
{

	std::ostrstream longstring;
	longstring << "Shot By Feds Event\n"
			   << "For : " << name << "\n"
			   << "Reason : " << reason
			   << '\x0';
	return longstring.str ();

}

bool ShotByFedsEvent::Load  ( FILE *file )
{

	LoadID ( file );

	if ( !UplinkEvent::Load ( file ) ) return false;

	// ReImagined: RiString; saves older than SAV59 (fixed-size fields) are no longer read.
	if ( !LoadDynamicStringPtr ( name, file ) ) return false;
	if ( !LoadDynamicStringPtr ( &reason, file ) ) return false;

	LoadID_END ( file );

	return true;

}

void ShotByFedsEvent::Save  ( FILE *file )
{

	SaveID ( file );

	UplinkEvent::Save ( file );

	SaveDynamicString ( name, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( reason, file );

	SaveID_END ( file );

}

void ShotByFedsEvent::Print ()
{

	printf ( "ShotByFedsEvent : for %s\n", name.c_str () );
	UplinkEvent::Print ();
	printf ( "Reason : %s\n", reason );

}

char *ShotByFedsEvent::GetID ()
{

	return "EVT_SHOT";

}

int   ShotByFedsEvent::GetOBJECTID ()
{

	return OID_SHOTBYFEDSEVENT;

}
