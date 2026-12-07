
#include <strstream>

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "game/game.h"

#include "world/world.h"
#include "world/agent.h"
#include "world/company/mission.h"
#include "world/scheduler/attemptmissionevent.h"

#include "reimagined/difficulty/difficulty_game.h"	// ReImagined (C6)
#include "mmgr.h"


AttemptMissionEvent::AttemptMissionEvent ()
{

	agentname = "";				// ReImagined: RiString

}

AttemptMissionEvent::~AttemptMissionEvent ()
{
}

void AttemptMissionEvent::Run ()
{

	Agent *agent = (Agent *) game->GetWorld ()->GetPerson ( agentname );
	UplinkAssert (agent);

	if ( RiDiffNpcAttemptFails () ) {					// ReImagined (C6): on easier settings rival agents sometimes fail
		Mission *failed = agent->missions.GetData (0);
		if ( failed ) { delete failed; agent->missions.RemoveData (0); }
		return;
	}

	agent->AttemptMission ();

}

void AttemptMissionEvent::SetAgentName ( const char *newagentname )		// ReImagined: const
{

	agentname = newagentname;		// ReImagined: RiString, any length

}

char *AttemptMissionEvent::GetShortString ()
{

	size_t shortstringsize = strlen(agentname) + 32;
	char *shortstring = new char [shortstringsize];
	UplinkSnprintf ( shortstring, shortstringsize, "Attempt Mission for %s", agentname.c_str () );
	return shortstring;

}

char *AttemptMissionEvent::GetLongString ()
{

	Agent *agent = (Agent *) game->GetWorld ()->GetPerson ( agentname );
	UplinkAssert (agent);

	Mission *m = agent->missions.GetData (0);
	UplinkAssert (m);

	std::ostrstream longstring;
	longstring << "Attempt Mission Event:\n"
			   << "Agent : " << agentname << "\n"
			   << "Agents next mission : " << m->description
			   << '\x0';

	return longstring.str ();

}


bool AttemptMissionEvent::Load ( FILE *file )
{

	LoadID ( file );

	if ( !UplinkEvent::Load ( file ) ) return false;

	// ReImagined: RiString; saves older than SAV59 (fixed-size fields) are no longer read.
	if ( !LoadDynamicStringPtr ( agentname, file ) ) return false;

	LoadID_END ( file );

	return true;

}

void AttemptMissionEvent::Save ( FILE *file )
{

	SaveID ( file );

	UplinkEvent::Save ( file );

	SaveDynamicString ( agentname, file );		// ReImagined: RiString, no length limit

	SaveID_END ( file );

}

void AttemptMissionEvent::Print ()
{

	printf ( "AttemptMissionEvent : agentname=%s\n", agentname.c_str () );

	UplinkEvent::Print ();

}

char *AttemptMissionEvent::GetID ()
{

	return "EVT_AME";

}

int AttemptMissionEvent::GetOBJECTID ()
{

	return OID_ATTEMPTMISSIONEVENT;

}
