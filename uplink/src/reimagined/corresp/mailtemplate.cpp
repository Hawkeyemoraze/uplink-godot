// ReImagined (F-MAIL): see mailtemplate.h

#include <stdio.h>
#include <stdlib.h>

#include "reimagined/corresp/mailtemplate.h"

static RiTokenFn g_fallback = 0;
static void     *g_fallbackUser = 0;

void RiTokenSetFallback ( RiTokenFn fn, void *user ) { g_fallback = fn; g_fallbackUser = user; }

std::string RiFormatMoney ( long long credits )
{
    char digits [32];
    snprintf ( digits, sizeof ( digits ), "%lld", credits < 0 ? -credits : credits );
    std::string d = digits, out;
    for ( size_t i = 0; i < d.size (); ++i ) {
        if ( i > 0 && ( d.size () - i ) % 3 == 0 ) out += ',';
        out += d [i];
    }
    return ( credits < 0 ? "-" : "" ) + out + "c";
}

std::string RiTokenExpand ( const std::string &text, RiTokenFn fn, void *user )
{
    std::string out;
    out.reserve ( text.size () + 32 );
    for ( size_t i = 0; i < text.size (); ++i ) {
        char c = text [i];
        if ( c != '{' ) { out += c; continue; }
        if ( i + 1 < text.size () && text [i + 1] == '{' ) { out += '{'; ++i; continue; }
        size_t end = text.find ( '}', i + 1 );
        if ( end == std::string::npos ) { out += c; continue; }
        std::string token = text.substr ( i + 1, end - i - 1 ), value;
        bool ok = ( fn && fn ( token, value, user ) ) || ( g_fallback && g_fallback ( token, value, g_fallbackUser ) );
        if ( !ok && token.compare ( 0, 6, "money:" ) == 0 ) { value = RiFormatMoney ( atoll ( token.c_str () + 6 ) ); ok = true; }
        if ( ok ) out += value;
        else      out += text.substr ( i, end - i + 1 );
        i = end;
    }
    return out;
}
