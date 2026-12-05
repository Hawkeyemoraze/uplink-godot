// ReImagined (C6-b): the in-game manual's topics. See manualdata.h.

#include <ctype.h>

#include <algorithm>

#include "reimagined/data/rijson.h"
#include "reimagined/tutorial/manualdata.h"

const RiManualTopic *RiManualData::Find ( const std::string &id ) const
{
    for ( size_t i = 0; i < topics.size (); ++i ) if ( topics [i].id == id ) return &topics [i];
    return NULL;
}

static bool Lines ( const RiJson *v, std::vector<std::string> &out )
{
    out.clear ();
    if ( !v ) return false;
    if ( v->IsString () ) { out.push_back ( v->string ); return true; }
    if ( !v->IsArray () ) return false;
    for ( size_t i = 0; i < v->items.size (); ++i ) {
        if ( !v->items [i].IsString () ) return false;
        out.push_back ( v->items [i].string );
    }
    return true;
}

std::string RiManualTitleFromName ( const std::string &name )
{
    std::string t = name;
    for ( size_t i = 0; i < t.size (); ++i ) if ( t [i] == '_' ) t [i] = ' ';
    return t;
}

static void Put ( RiManualData &data, const RiManualTopic &topic )
{
    for ( size_t i = 0; i < data.topics.size (); ++i )
        if ( data.topics [i].id == topic.id ) { data.topics [i] = topic; return; }
    data.topics.push_back ( topic );
}

static void Remove ( RiManualData &data, const std::string &id )
{
    for ( size_t i = 0; i < data.topics.size (); ++i )
        if ( data.topics [i].id == id ) { data.topics.erase ( data.topics.begin () + i ); return; }
}

static void FromRows ( const RiJson *rows, const char *prefix, const char *category, const std::string &source, RiManualData &data, std::vector<std::string> &warnings )
{
    if ( !rows || !rows->IsArray () ) return;
    for ( size_t i = 0; i < rows->items.size (); ++i ) {
        const RiJson &row = rows->items [i];
        const RiJson *m = row.Get ( "manual" );
        if ( !m ) continue;
        std::string name = row.GetString ( "name", "" );
        RiManualTopic t;
        if ( name.empty () || !Lines ( m, t.lines ) ) { warnings.push_back ( source + ": a \"manual\" field needs a row \"name\" and text lines (skipped)" ); continue; }
        t.id = std::string ( prefix ) + name;
        t.category = category;
        t.title = row.GetString ( "manual_title", RiManualTitleFromName ( name ).c_str () );
        Put ( data, t );
    }
}

void RiManualMergeFile ( const RiJson &root, const std::string &source, RiManualData &data, std::vector<std::string> &warnings )
{
    FromRows ( root.Get ( "software" ), "sw.", "software", source, data, warnings );
    FromRows ( root.Get ( "hardware" ), "hw.", "hardware", source, data, warnings );
    const RiJson *topics = root.Get ( "topics" );
    if ( !topics || !topics->IsArray () ) return;
    for ( size_t i = 0; i < topics->items.size (); ++i ) {
        const RiJson &j = topics->items [i];
        std::string id = j.GetString ( "id", "" );
        if ( id.empty () || id.find ( ' ' ) != std::string::npos ) { warnings.push_back ( source + ": a manual topic needs an \"id\" without spaces (skipped)" ); continue; }
        if ( j.GetBool ( "remove", false ) ) { Remove ( data, id ); continue; }
        RiManualTopic t;
        if ( const RiManualTopic *old = data.Find ( id ) ) t = *old;
        t.id = id;
        t.category = j.GetString ( "category", t.category.empty () ? "system" : t.category.c_str () );
        t.title = j.GetString ( "title", t.title.empty () ? id.c_str () : t.title.c_str () );
        if ( j.Has ( "lines" ) && !Lines ( j.Get ( "lines" ), t.lines ) ) { warnings.push_back ( source + ": topic \"" + id + "\" has bad \"lines\" (skipped)" ); continue; }
        Put ( data, t );
    }
}

std::vector<std::string> RiManualCategories ( const RiManualData &data )
{
    std::vector<std::string> out;
    static const char *standard [] = { "software", "hardware", "screen", "system", NULL };
    for ( int i = 0; standard [i]; ++i ) {
        for ( size_t k = 0; k < data.topics.size (); ++k ) if ( data.topics [k].category == standard [i] ) { out.push_back ( standard [i] ); break; }
    }
    for ( size_t k = 0; k < data.topics.size (); ++k )
        if ( std::find ( out.begin (), out.end (), data.topics [k].category ) == out.end () ) out.push_back ( data.topics [k].category );
    return out;
}

static std::string Lower ( std::string s ) { for ( size_t i = 0; i < s.size (); ++i ) s [i] = (char) tolower ( (unsigned char) s [i] ); return s; }

std::vector<int> RiManualTopicsIn ( const RiManualData &data, const std::string &category )
{
    std::vector<int> out;
    for ( size_t i = 0; i < data.topics.size (); ++i ) if ( data.topics [i].category == category ) out.push_back ( (int) i );
    std::stable_sort ( out.begin (), out.end (), [&data]( int a, int b ) { return Lower ( data.topics [a].title ) < Lower ( data.topics [b].title ); } );
    return out;
}

void RiManualWrap ( const std::vector<std::string> &lines, size_t width, std::vector<std::string> &out )
{
    if ( width < 8 ) width = 8;
    for ( size_t n = 0; n < lines.size (); ++n ) {
        const std::string &s = lines [n];
        if ( s.empty () ) { out.push_back ( s ); continue; }
        size_t at = 0;
        while ( at < s.size () ) {
            while ( at < s.size () && s [at] == ' ' ) ++at;
            if ( at >= s.size () ) break;
            size_t end = at + width;
            if ( end >= s.size () ) { out.push_back ( s.substr ( at ) ); break; }
            size_t cut = s.rfind ( ' ', end );
            if ( cut == std::string::npos || cut <= at ) cut = end;
            out.push_back ( s.substr ( at, cut - at ) );
            at = cut;
        }
    }
}
