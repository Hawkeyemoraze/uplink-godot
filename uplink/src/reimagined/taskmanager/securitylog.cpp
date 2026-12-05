// ReImagined (A11): see securitylog.h

#include "app/globals.h"
#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"

#include "reimagined/taskmanager/softwarerules.h"
#include "reimagined/taskmanager/securitylog.h"

#include "mmgr.h"

void RiLeaveSuspiciousLog ( Computer *comp, int kind )
{

	if ( !comp ) return;

	char text [128];
	RiSecurityToolLogText ( kind, text, sizeof ( text ) );

	char *ghost = game->GetWorld ()->GetPlayer ()->GetConnection ()->GetGhost ();

	AccessLog *log = new AccessLog ();
	log->SetProperties ( &(game->GetWorld ()->date), ghost ? ghost : (char *) "", "PLAYER",
						 LOG_SUSPICIOUS, LOG_TYPE_TEXT );
	log->SetData1 ( text );

	comp->logbank.AddLog ( log );

}
