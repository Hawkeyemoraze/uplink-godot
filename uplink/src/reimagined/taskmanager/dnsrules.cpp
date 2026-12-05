// ReImagined (B8): see dnsrules.h

#include <string.h>

#include "reimagined/taskmanager/dnsrules.h"

static char Low ( char c ) { return ( c >= 'A' && c <= 'Z' ) ? (char) ( c + 32 ) : c; }

void RiDnsNormalise ( const char *query, char *buffer, int buffersize )
{
    if ( buffersize <= 0 ) return;
    buffer [0] = 0;
    if ( !query ) return;

    while ( *query == ' ' || *query == '\t' || *query == '\r' || *query == '\n' ) ++query;
    if ( strncmp ( query, "http://", 7 ) == 0 || strncmp ( query, "HTTP://", 7 ) == 0 ) query += 7;

    int n = 0;
    while ( query [n] && n < buffersize - 1 ) { buffer [n] = Low ( query [n] ); ++n; }
    buffer [n] = 0;

    while ( n > 0 && ( buffer [n - 1] == ' ' || buffer [n - 1] == '\t' || buffer [n - 1] == '\r' ||
                       buffer [n - 1] == '\n' || buffer [n - 1] == '/' || buffer [n - 1] == '.' ) )
        buffer [--n] = 0;
}

int RiDnsRootCount ( float version )
{
    return version >= 2.0f ? 2 : 1;
}

bool RiDnsMatches ( const char *q, const char *hostname, const char *systemname )
{
    if ( !q || !*q ) return false;
    char b [256];
    if ( hostname )   { RiDnsNormalise ( hostname, b, sizeof ( b ) );   if ( strcmp ( b, q ) == 0 ) return true; }
    if ( systemname ) { RiDnsNormalise ( systemname, b, sizeof ( b ) ); if ( strcmp ( b, q ) == 0 ) return true; }
    return false;
}
