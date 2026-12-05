// ReImagined (A11): leaves the suspicious log of a "loud" security tool on a machine.

#ifndef _included_reimagined_securitylog_h
#define _included_reimagined_securitylog_h

class Computer;

// kind: RI_LOGKIND_* from softwarerules.h. The log comes from the player's apparent
// source (the last bounce), is marked LOG_SUSPICIOUS and so goes through the normal
// notice / investigate / trace chain in Computer::Update unless it is deleted first.
void RiLeaveSuspiciousLog ( Computer *comp, int kind );

#endif
