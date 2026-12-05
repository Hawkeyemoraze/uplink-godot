// ReImagined (C6-b): tutorial chapters and runner state. See tutorialrules.h.

#include <stdlib.h>

#include <algorithm>
#include <sstream>

#include "reimagined/tutorial/tutorialrules.h"

const RiTutChapter *RiTutData::Find ( const std::string &id ) const
{
    for ( size_t i = 0; i < chapters.size (); ++i ) if ( chapters [i].id == id ) return &chapters [i];
    return NULL;
}

static bool GoodId ( const std::string &id )
{
    if ( id.empty () || id.size () > 40 ) return false;
    for ( size_t i = 0; i < id.size (); ++i ) if ( id [i] == ' ' || id [i] == '\n' || id [i] == '=' ) return false;
    return true;
}

bool RiTutMatch ( const std::string &pattern, const std::string &name )
{
    if ( pattern.empty () ) return false;
    if ( pattern [pattern.size () - 1] == '*' ) return name.compare ( 0, pattern.size () - 1, pattern, 0, pattern.size () - 1 ) == 0;
    return pattern == name;
}

void RiTutMerge ( const RiJson &root, const std::string &source, RiTutData &data, std::vector<std::string> &warnings )
{
    const RiJson *chapters = root.Get ( "chapters" );
    if ( !chapters || !chapters->IsArray () ) return;
    for ( size_t i = 0; i < chapters->items.size (); ++i ) {
        const RiJson &c = chapters->items [i];
        std::string id = c.GetString ( "id", "" );
        if ( !GoodId ( id ) ) { warnings.push_back ( source + ": a chapter needs an \"id\" without spaces (skipped)" ); continue; }
        size_t at = 0;
        while ( at < data.chapters.size () && data.chapters [at].id != id ) ++at;
        if ( c.GetBool ( "remove", false ) ) { if ( at < data.chapters.size () ) data.chapters.erase ( data.chapters.begin () + at ); continue; }

        RiTutChapter ch;
        ch.id = id;
        ch.title = c.GetString ( "title", id.c_str () );
        ch.order = c.GetInt ( "order", 100 );
        if ( const RiJson *setup = c.Get ( "setup" ) ) {
            if ( const RiJson *sv = setup->Get ( "servers" ) )
                for ( size_t k = 0; sv->IsArray () && k < sv->items.size (); ++k ) if ( sv->items [k].IsString () ) ch.servers.push_back ( sv->items [k].string );
            if ( const RiJson *gv = setup->Get ( "give" ) )
                for ( size_t k = 0; gv->IsArray () && k < gv->items.size (); ++k ) {
                    RiTutGive g;
                    g.name = gv->items [k].GetString ( "name", "" );
                    g.type = gv->items [k].GetString ( "type", "other" );
                    const RiJson *ver = gv->items [k].Get ( "version" );
                    if ( ver && ver->IsNumber () ) g.version = ver->number;
                    g.size = gv->items [k].GetInt ( "size", 1 );
                    if ( g.name.empty () || g.size < 1 ) warnings.push_back ( source + ": chapter \"" + id + "\" gives software without a name or size (ignored)" );
                    else ch.give.push_back ( g );
                }
        }
        const RiJson *steps = c.Get ( "steps" );
        bool bad = false;
        if ( !steps || !steps->IsArray () || steps->items.empty () ) { warnings.push_back ( source + ": chapter \"" + id + "\" has no steps (skipped)" ); continue; }
        for ( size_t k = 0; k < steps->items.size () && !bad; ++k ) {
            const RiJson &s = steps->items [k];
            RiTutStep st;
            st.id = s.GetString ( "id", "" );
            st.text = s.GetString ( "text", "" );
            st.highlight = s.GetString ( "highlight", "" );
            st.showScreen = s.GetString ( "show_screen", "" );
            const RiJson *until = s.Get ( "until" );
            if ( !GoodId ( st.id ) || st.text.empty () || !until || until->IsNull () ) {
                warnings.push_back ( source + ": chapter \"" + id + "\" step " + std::to_string ( k + 1 ) + " needs \"id\", \"text\" and \"until\" (chapter skipped)" );
                bad = true; break;
            }
            for ( size_t m = 0; m < ch.steps.size (); ++m )
                if ( ch.steps [m].id == st.id ) { warnings.push_back ( source + ": chapter \"" + id + "\" repeats step id \"" + st.id + "\" (chapter skipped)" ); bad = true; }
            st.until = *until;
            ch.steps.push_back ( st );
        }
        if ( bad ) continue;
        if ( at < data.chapters.size () ) data.chapters [at] = ch; else data.chapters.push_back ( ch );
    }
}

std::vector<int> RiTutOrder ( const RiTutData &data )
{
    std::vector<int> out;
    for ( size_t i = 0; i < data.chapters.size (); ++i ) out.push_back ( (int) i );
    std::stable_sort ( out.begin (), out.end (), [&data]( int a, int b ) { return data.chapters [a].order < data.chapters [b].order; } );
    return out;
}

bool RiTutStart ( const RiTutData &data, RiTutProgress &p, const std::string &chapter )
{
    const RiTutChapter *c = data.Find ( chapter );
    if ( !c || c->steps.empty () ) return false;
    p.chapter = chapter;
    p.step = 0;
    return true;
}

const RiTutStep *RiTutCurrent ( const RiTutData &data, const RiTutProgress &p )
{
    const RiTutChapter *c = p.chapter.empty () ? NULL : data.Find ( p.chapter );
    if ( !c || p.step < 0 || p.step >= (int) c->steps.size () ) return NULL;
    return &c->steps [p.step];
}

int RiTutChaptersDone ( const RiTutData &data, const RiTutProgress &p )
{
    int n = 0;
    for ( size_t i = 0; i < data.chapters.size (); ++i ) if ( p.done.count ( data.chapters [i].id ) ) ++n;
    return n;
}

RiTutEvent RiTutAdvance ( const RiTutData &data, RiTutProgress &p )
{
    const RiTutChapter *c = p.chapter.empty () ? NULL : data.Find ( p.chapter );
    if ( !c ) return RI_TUT_NONE;
    if ( ++p.step < (int) c->steps.size () ) return RI_TUT_STEP;
    p.done.insert ( c->id );
    p.chapter.clear ();
    p.step = 0;
    return RiTutChaptersDone ( data, p ) >= (int) data.chapters.size () ? RI_TUT_ALL_DONE : RI_TUT_CHAPTER_DONE;
}

void RiTutStop ( RiTutProgress &p ) { p.chapter.clear (); p.step = 0; }

std::string RiTutProgressToText ( const RiTutProgress &p )
{
    std::ostringstream out;
    out << "chapter " << p.chapter << "\nstep " << p.step << "\ndont_ask " << ( p.dontAsk ? 1 : 0 ) << "\nasked " << ( p.asked ? 1 : 0 ) << "\n";
    for ( std::set<std::string>::const_iterator it = p.done.begin (); it != p.done.end (); ++it ) out << "done " << *it << "\n";
    return out.str ();
}

bool RiTutProgressFromText ( const std::string &text, RiTutProgress &out )
{
    RiTutProgress p;
    std::istringstream in ( text );
    std::string line;
    while ( std::getline ( in, line ) ) {
        size_t sp = line.find ( ' ' );
        std::string key = line.substr ( 0, sp ), val = sp == std::string::npos ? "" : line.substr ( sp + 1 );
        if ( key == "chapter" ) p.chapter = val;
        else if ( key == "step" ) p.step = atoi ( val.c_str () );
        else if ( key == "dont_ask" ) p.dontAsk = val == "1";
        else if ( key == "asked" ) p.asked = val == "1";
        else if ( key == "done" && !val.empty () ) p.done.insert ( val );
        else if ( !key.empty () ) return false;
    }
    if ( p.step < 0 ) return false;
    out = p;
    return true;
}
