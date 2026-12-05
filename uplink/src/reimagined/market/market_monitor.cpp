// ReImagined (B5): Market monitor. See market_monitor.h.

#include "stdafx.h"

#include <GL/gl.h>
#include <GL/glu.h>

#include <algorithm>
#include <string>
#include <vector>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "options/options.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"

#include "reimagined/core/hudbuttons.h"
#include "reimagined/core/screenregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/market/market.h"
#include "reimagined/market/market_game.h"
#include "reimagined/market/market_monitor.h"

#define ROW_H       17
#define MAX_ROWS    48
#define GRAPH_H     60

enum { PAGE_OVERVIEW = 0, PAGE_LIST, PAGE_DETAIL };

static int          g_page = PAGE_OVERVIEW;
static int          g_back = PAGE_OVERVIEW;     // where "back" from the detail page goes
static int          g_top = 0;
static int          g_rows = 8;
static int          g_x0, g_y0, g_w, g_h;
static std::string  g_company;                  // detail page
static std::string  g_rowCompany [MAX_ROWS];    // what a click on row i opens ("" = nothing)
static long long    g_shownHour = -1;

static void Rebuild ();

// --- translated labels ----------------------------------------------------------

static const char *SectorLabel ( int sector )
{
    switch ( sector ) {
        case RI_SECTOR_TECH:        return UT ( "market.sector.tech", "Technology" );
        case RI_SECTOR_FINANCE:     return UT ( "market.sector.finance", "Finance" );
        case RI_SECTOR_BIOTECH:     return UT ( "market.sector.biotech", "Biotech" );
        case RI_SECTOR_INDUSTRIAL:  return UT ( "market.sector.industrial", "Industrial" );
        case RI_SECTOR_DEFENCE:     return UT ( "market.sector.defence", "Defence" );
        case RI_SECTOR_MEDIA:       return UT ( "market.sector.media", "Media" );
        case RI_SECTOR_ENERGY:      return UT ( "market.sector.energy", "Energy" );
        case RI_SECTOR_CONSUMER:    return UT ( "market.sector.consumer", "Consumer" );
    }
    return "";
}

static const char *LifeLabel ( int life )
{
    switch ( life ) {
        case RI_LIFE_STABLE:            return UT ( "market.life.stable", "Stable" );
        case RI_LIFE_EXPANDING:         return UT ( "market.life.expanding", "Expanding" );
        case RI_LIFE_DEFENSIVE:         return UT ( "market.life.defensive", "Defensive" );
        case RI_LIFE_RUTHLESS:          return UT ( "market.life.ruthless", "Ruthless" );
        case RI_LIFE_DISTRESSED:        return UT ( "market.life.distressed", "Distressed" );
        case RI_LIFE_INVESTIGATED:      return UT ( "market.life.investigated", "Investigated" );
        case RI_LIFE_ADMINISTRATION:    return UT ( "market.life.administration", "Suspended" );
        case RI_LIFE_DEFUNCT:           return UT ( "market.life.defunct", "Delisted" );
    }
    return "";
}

static const char *LifeTip ( int life )
{
    switch ( life ) {
        case RI_LIFE_STABLE:            return UT ( "market.lifetip.stable", "Business as usual. Ordinary contracts at ordinary pay." );
        case RI_LIFE_EXPANDING:         return UT ( "market.lifetip.expanding", "Growing fast and flush with cash. Hires often, pays well, wants rivals' research." );
        case RI_LIFE_DEFENSIVE:         return UT ( "market.lifetip.defensive", "Recently hurt. Wants attackers traced and its own records protected." );
        case RI_LIFE_RUTHLESS:          return UT ( "market.lifetip.ruthless", "Playing dirty. Sabotage and framing jobs, and it pays for silence." );
        case RI_LIFE_DISTRESSED:        return UT ( "market.lifetip.distressed", "Short of cash. Pays badly, except for the occasional desperate gamble." );
        case RI_LIFE_INVESTIGATED:      return UT ( "market.lifetip.investigated", "Under investigation. Pays over the odds to make records disappear." );
        case RI_LIFE_ADMINISTRATION:    return UT ( "market.lifetip.administration", "In administration. Trading suspended, no contracts until it is rescued." );
        case RI_LIFE_DEFUNCT:           return UT ( "market.lifetip.defunct", "Liquidated. Gone for good." );
    }
    return "";
}

static const char *KindLabel ( int kind )
{
    switch ( kind ) {
        case 1:  return UT ( "market.kind.steal", "Stealing files" );
        case 2:  return UT ( "market.kind.destroy", "Destroying files" );
        case 3:  return UT ( "market.kind.find", "Finding data" );
        case 4:  return UT ( "market.kind.change", "Changing records" );
        case 5:  return UT ( "market.kind.frame", "Framing people" );
        case 6:  return UT ( "market.kind.trace", "Tracing hackers" );
        case 7:  return UT ( "market.kind.account", "Moving money" );
        case 8:  return UT ( "market.kind.computer", "Destroying systems" );
        case 9:  return UT ( "market.kind.company", "Ruining a rival" );
        case 10: return UT ( "market.kind.user", "Removing people" );
    }
    return "";
}

static const char *MoodLabel ( int mood )
{
    if ( mood <= -60 ) return UT ( "market.mood.panic", "Panic" );
    if ( mood <= -25 ) return UT ( "market.mood.fear", "Fearful" );
    if ( mood <   25 ) return UT ( "market.mood.calm", "Calm" );
    if ( mood <   60 ) return UT ( "market.mood.confident", "Confident" );
    return UT ( "market.mood.euphoria", "Euphoric" );
}

static std::string Pct ( double v )
{
    char b [32];
    UplinkSnprintf ( b, sizeof ( b ), "%+.1f%%", v );
    return b;
}

// --- rows -----------------------------------------------------------------------

static void RowName ( char *out, size_t size, const char *kind, int i )
{
    UplinkSnprintf ( out, size, "ri_b5_%s %d", kind, i );
}

static void RemoveRows ()
{
    for ( int i = 0; i < MAX_ROWS; ++i ) {
        char n [32];
        RowName ( n, sizeof ( n ), "label", i ); EclRemoveButton ( n );
        RowName ( n, sizeof ( n ), "value", i ); EclRemoveButton ( n );
        g_rowCompany [i].clear ();
    }
    EclRemoveButton ( "ri_b5_graph" );
}

static void OpenCompany ( const std::string &name )
{
    if ( name.empty () ) return;
    if ( g_page != PAGE_DETAIL ) g_back = g_page;
    g_company = name;
    g_page = PAGE_DETAIL;
    Rebuild ();
}

static void RowClick ( Button *button )
{
    int i = -1;
    const char *space = strrchr ( button->name, ' ' );
    if ( space ) i = atoi ( space + 1 );
    if ( i < 0 || i >= MAX_ROWS ) return;
    std::string name = g_rowCompany [i];        // copy: Rebuild clears the table
    OpenCompany ( name );
}

// y is relative to the first row; returns the next free row index
static int Row ( int i, int yoffset, const char *label, const char *tip, const char *value, const char *company = NULL )
{
    if ( i >= MAX_ROWS ) return i;
    char l [32], v [32];
    RowName ( l, sizeof ( l ), "label", i );
    RowName ( v, sizeof ( v ), "value", i );
    int y = g_y0 + 44 + yoffset + i * ROW_H;
    int valuew = value && *value ? 78 : 0;
    EclRegisterButton ( g_x0, y, g_w - valuew - ( valuew ? 4 : 0 ), 15, (char *) label, (char *) tip, l );
    if ( valuew ) EclRegisterButton ( g_x0 + g_w - valuew, y, valuew, 15, (char *) value, (char *) tip, v );
    if ( company && *company ) {
        g_rowCompany [i] = company;
        EclRegisterButtonCallbacks ( l, textbutton_draw, RowClick, button_click, button_highlight );
        if ( valuew ) EclRegisterButtonCallbacks ( v, textbutton_draw, RowClick, button_click, button_highlight );
    }
    else {
        EclRegisterButtonCallbacks ( l, textbutton_draw, NULL, NULL, NULL );
        if ( valuew ) EclRegisterButtonCallbacks ( v, textbutton_draw, NULL, NULL, NULL );
    }
    return i + 1;
}

static void SetCaption ( const char *name, const char *text )
{
    if ( EclGetButton ( (char *) name ) ) EclGetButton ( (char *) name )->SetCaption ( (char *) text );
}

static std::string PriceAndChange ( const RiMktCompany &c )
{
    char b [48];
    if ( c.life == RI_LIFE_DEFUNCT )            return LifeLabel ( c.life );
    if ( c.life == RI_LIFE_ADMINISTRATION )     return LifeLabel ( c.life );
    UplinkSnprintf ( b, sizeof ( b ), "%d %+.1f%%", (int) ( c.price + 0.5 ), c.DayChangePct () );
    return b;
}

// --- price graph ------------------------------------------------------------------

static void GraphDraw ( Button *button, bool highlighted, bool clicked )
{
    clear_draw ( button->x, button->y, button->width, button->height );

    const RiMktCompany *c = RiMarketGet ().Find ( g_company.c_str () );
    const std::vector<float> *series = c ? &c->daily : &RiMarketGet ().IndexDaily ();
    float last = c ? (float) c->price : (float) RiMarketGet ().Index ();

    std::vector<float> points ( series->begin (), series->end () );
    points.push_back ( last );
    if ( points.size () > 60 ) points.erase ( points.begin (), points.end () - 60 );

    float lo = points [0], hi = points [0];
    for ( size_t i = 1; i < points.size (); ++i ) { lo = std::min ( lo, points [i] ); hi = std::max ( hi, points [i] ); }
    if ( hi - lo < 0.001f ) { hi += 1.0f; lo -= 1.0f; }

    int x0 = button->x + 2, x1 = button->x + button->width - 3;
    int y0 = button->y + 3, y1 = button->y + button->height - 4;

    glColor4f ( 0.25f, 0.3f, 0.55f, 1.0f );
    glBegin ( GL_LINE_LOOP );
        glVertex2i ( button->x, button->y );
        glVertex2i ( button->x + button->width - 1, button->y );
        glVertex2i ( button->x + button->width - 1, button->y + button->height - 1 );
        glVertex2i ( button->x, button->y + button->height - 1 );
    glEnd ();

    if ( points.size () >= 2 ) {
        bool up = points.back () >= points.front ();
        if ( up ) glColor4f ( 0.3f, 0.9f, 0.4f, 1.0f );
        else      glColor4f ( 0.95f, 0.35f, 0.3f, 1.0f );
        glBegin ( GL_LINE_STRIP );
        for ( size_t i = 0; i < points.size (); ++i ) {
            double fx = (double) i / ( points.size () - 1 );
            double fy = ( points [i] - lo ) / ( hi - lo );
            glVertex2d ( x0 + fx * ( x1 - x0 ), y1 - fy * ( y1 - y0 ) );
        }
        glEnd ();
    }
}

static void AddGraph ( int y, const char *tip )
{
    EclRegisterButton ( g_x0, y, g_w, GRAPH_H, "", (char *) tip, "ri_b5_graph" );
    EclRegisterButtonCallbacks ( "ri_b5_graph", GraphDraw, NULL, NULL, NULL );
}

// --- pages ------------------------------------------------------------------------

struct ByChange {
    bool operator () ( const RiMktCompany *a, const RiMktCompany *b ) const { return a->DayChangePct () > b->DayChangePct (); }
};
struct ByName {
    bool operator () ( const RiMktCompany *a, const RiMktCompany *b ) const { return a->name < b->name; }
};

static void BuildOverview ( char *status, size_t statusSize )
{
    RiMarket &m = RiMarketGet ();
    SetCaption ( "ri_b5_page", UT ( "market.mon.page_overview", "Overview (click for all companies)" ) );

    char v [64];
    int i = 0;
    UplinkSnprintf ( v, sizeof ( v ), "%.0f %+.1f%%", m.Index (), m.IndexDayChangePct () );
    i = Row ( i, 0, UT ( "market.mon.index", "Uplink Composite" ), UT ( "market.mon.index_tip", "Value of every listed company, 1000 at the start" ), v );
    i = Row ( i, 0, UT ( "market.mon.mood", "Market mood" ), UT ( "market.mon.mood_tip", "Frightened markets mean defensive companies and security work" ), MoodLabel ( m.Mood () ) );
    UplinkSnprintf ( v, sizeof ( v ), "%d / 100", (int) ( m.Notoriety () + 0.5 ) );
    i = Row ( i, 0, UT ( "market.mon.notoriety", "Your notoriety" ), UT ( "market.mon.notoriety_tip", "How well the corporate world knows what you do. Fades slowly." ), v );

    AddGraph ( g_y0 + 44 + i * ROW_H + 2, UT ( "market.mon.graph_index", "The index over the last 60 days" ) );
    int yoff = GRAPH_H + 6;

    std::vector<const RiMktCompany *> list;
    for ( int k = 0; k < m.NumCompanies (); ++k )
        if ( m.GetCompany ( k )->IsTrading () ) list.push_back ( m.GetCompany ( k ) );
    std::sort ( list.begin (), list.end (), ByChange () );

    int room = g_rows - i - ( yoff + ROW_H - 1 ) / ROW_H;
    int each = ( room - 2 ) / 2;
    if ( each > 6 ) each = 6;
    if ( each < 1 ) each = 1;
    if ( each * 2 > (int) list.size () ) each = (int) list.size () / 2;

    i = Row ( i, yoff, UT ( "market.mon.gainers", "TODAY'S GAINERS" ), "", "" );
    for ( int k = 0; k < each; ++k )
        i = Row ( i, yoff, list [k]->name.c_str (), UT ( "market.mon.open_tip", "Click for the company's details" ), PriceAndChange ( *list [k] ).c_str (), list [k]->name.c_str () );
    i = Row ( i, yoff, UT ( "market.mon.losers", "TODAY'S LOSERS" ), "", "" );
    for ( int k = 0; k < each; ++k ) {
        const RiMktCompany *c = list [list.size () - 1 - k];
        i = Row ( i, yoff, c->name.c_str (), UT ( "market.mon.open_tip", "Click for the company's details" ), PriceAndChange ( *c ).c_str (), c->name.c_str () );
    }

    UtFormat ( status, statusSize, UT ( "market.mon.status_overview", "{1} companies trading" ), UtArg ( m.NumTrading () ) );
}

static void BuildList ( char *status, size_t statusSize )
{
    RiMarket &m = RiMarketGet ();
    SetCaption ( "ri_b5_page", UT ( "market.mon.page_list", "All companies (click for overview)" ) );

    std::vector<const RiMktCompany *> list;
    for ( int k = 0; k < m.NumCompanies (); ++k ) list.push_back ( m.GetCompany ( k ) );
    std::sort ( list.begin (), list.end (), ByName () );

    int n = (int) list.size ();
    if ( g_top >= n ) g_top = n > g_rows ? n - g_rows : 0;
    if ( g_top < 0 ) g_top = 0;
    for ( int i = 0; i < g_rows && g_top + i < n; ++i ) {
        const RiMktCompany *c = list [g_top + i];
        Row ( i, 0, c->name.c_str (), LifeTip ( c->life ), PriceAndChange ( *c ).c_str (), c->name.c_str () );
    }
    int last = g_top + g_rows < n ? g_top + g_rows : n;
    UtFormat ( status, statusSize, UT ( "market.mon.status_list", "{1} to {2} of {3}" ), UtArg ( n ? g_top + 1 : 0 ), UtArg ( last ), UtArg ( n ) );
}

static void BuildDetail ( char *status, size_t statusSize )
{
    RiMarket &m = RiMarketGet ();
    const RiMktCompany *c = m.Find ( g_company.c_str () );
    if ( !c ) { g_page = g_back; Rebuild (); return; }

    SetCaption ( "ri_b5_page", c->name.c_str () );

    char v [64];
    int i = 0;
    const char *none = "";

    if ( c->IsTrading () ) UplinkSnprintf ( v, sizeof ( v ), "%d %+.1f%%", (int) ( c->price + 0.5 ), c->DayChangePct () )
    else                   UplinkSnprintf ( v, sizeof ( v ), "%s", LifeLabel ( c->life ) )
    i = Row ( i, 0, UT ( "market.mon.price", "Share price" ), UT ( "market.mon.price_tip", "Latest price and the change since yesterday's close" ), v );

    AddGraph ( g_y0 + 44 + i * ROW_H + 2, UT ( "market.mon.graph_company", "Daily closing prices, up to 60 days" ) );
    int yoff = GRAPH_H + 6;

    i = Row ( i, yoff, UT ( "market.mon.month", "Last 30 days" ), none, Pct ( c->ChangePctOverDays ( 30 ) ).c_str () );
    i = Row ( i, yoff, UT ( "market.mon.sector", "Sector" ), none, SectorLabel ( c->sector ) );
    i = Row ( i, yoff, UT ( "market.mon.behaviour", "Behaviour" ), LifeTip ( c->life ), LifeLabel ( c->life ) );
    i = Row ( i, yoff, UT ( "market.mon.analysts", "Analysts say" ), UT ( "market.mon.analysts_tip", "The consensus rating. Changes move the price." ),
              c->rating > 0 ? UT ( "market.rating.buy", "Buy" ) : ( c->rating < 0 ? UT ( "market.rating.sell", "Sell" ) : UT ( "market.rating.hold", "Hold" ) ) );

    if ( c->takeoverTimer > 0 && !c->takeoverBidder.empty () )
        i = Row ( i, yoff, UT ( "market.mon.bid", "Bid from" ), UT ( "market.mon.bid_tip", "A takeover battle. Both sides are hiring." ), c->takeoverBidder.c_str (), c->takeoverBidder.c_str () );

    UplinkSnprintf ( v, sizeof ( v ), "%+d", (int) c->standing );
    i = Row ( i, yoff, UT ( "market.mon.standing", "Your standing" ), UT ( "market.mon.standing_tip", "-100 to 100. Work for them to raise it; get caught attacking them to lose it." ), v );
    UplinkSnprintf ( v, sizeof ( v ), "%d / 100", (int) c->heat );
    i = Row ( i, yoff, UT ( "market.mon.heat", "Suspicion of you" ), UT ( "market.mon.heat_tip", "How hard they are looking for whoever keeps attacking them" ), v );

    // What that means on the job board
    i = Row ( i, yoff, UT ( "market.mon.contracts", "CONTRACT OUTLOOK" ), none, none );
    double avg = 0; int trading = 0;
    for ( int k = 0; k < m.NumCompanies (); ++k )
        if ( m.GetCompany ( k )->IsTrading () ) { avg += m.HiringWeight ( m.GetCompany ( k ) ); ++trading; }
    if ( trading ) avg /= trading;
    double hiring = avg > 0 ? m.HiringWeight ( c ) / avg : 0;
    const char *hl = hiring <= 0.01 ? UT ( "market.hiring.none", "None" )
                   : hiring <  0.6  ? UT ( "market.hiring.rare", "Rarely" )
                   : hiring <  1.4  ? UT ( "market.hiring.normal", "Normal" )
                   :                  UT ( "market.hiring.often", "Often" );
    i = Row ( i, yoff, UT ( "market.mon.hiring", "Hires you" ), UT ( "market.mon.hiring_tip", "How often its contracts reach you, compared with the average company" ), hl );

    if ( c->IsTrading () ) {
        // kind 0: the base offer, without the per-contract gamble a distressed company may take
        UplinkSnprintf ( v, sizeof ( v ), "%d%%", (int) ( m.PriceOffer ( c, 0 ).multiplier * 100.0 + 0.5 ) );
        i = Row ( i, yoff, UT ( "market.mon.pay", "Pays" ), UT ( "market.mon.pay_tip", "Typical payment compared with the standard rate for the job" ), v );

        int best = 0, second = 0;
        for ( int kind = 1; kind <= 10; ++kind ) {
            double w = m.NeedWeight ( c, kind );
            if ( !best || w > m.NeedWeight ( c, best ) ) { second = best; best = kind; }
            else if ( !second || w > m.NeedWeight ( c, second ) ) second = kind;
        }
        if ( best && m.NeedWeight ( c, best ) > 1.05 ) {
            i = Row ( i, yoff, UT ( "market.mon.wants", "Wants most" ), none, none );
            i = Row ( i, yoff, ( std::string ( "  " ) + KindLabel ( best ) ).c_str (), none, none );
            if ( second && m.NeedWeight ( c, second ) > 1.05 )
                i = Row ( i, yoff, ( std::string ( "  " ) + KindLabel ( second ) ).c_str (), none, none );
        }
    }

    bool header = false;
    for ( int k = 0; k < RI_MKT_MAX_RIVALS; ++k ) {
        if ( c->rivals [k].empty () || !m.Find ( c->rivals [k].c_str () ) ) continue;
        if ( !header ) { i = Row ( i, yoff, UT ( "market.mon.rivals", "RIVALS" ), none, none ); header = true; }
        const RiMktCompany *r = m.Find ( c->rivals [k].c_str () );
        i = Row ( i, yoff, r->name.c_str (), UT ( "market.mon.open_tip", "Click for the company's details" ), PriceAndChange ( *r ).c_str (), r->name.c_str () );
    }

    snprintf ( status, statusSize, "%s", UT ( "market.mon.status_detail", "Click the name to go back" ) );
}

static void Rebuild ()
{
    RemoveRows ();
    g_shownHour = RiMarketHourNow ();

    char status [128];
    status [0] = '\0';

    if ( !RiMarketGet ().IsSeeded () || RiMarketGet ().NumCompanies () == 0 ) {
        SetCaption ( "ri_b5_page", UT ( "market.mon.closed", "The market is closed" ) );
        SetCaption ( "ri_b5_status", "" );
        return;
    }

    int page = g_page;
    if      ( page == PAGE_OVERVIEW )   BuildOverview ( status, sizeof ( status ) );
    else if ( page == PAGE_LIST )       BuildList ( status, sizeof ( status ) );
    else                                BuildDetail ( status, sizeof ( status ) );

    if ( page == g_page ) SetCaption ( "ri_b5_status", status );       // BuildDetail may have fallen back
}

// --- buttons ------------------------------------------------------------------------

static void TitleClick ( Button * ) { game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE ); }

static void PageClick ( Button * )
{
    if      ( g_page == PAGE_DETAIL )   g_page = g_back;
    else if ( g_page == PAGE_OVERVIEW ) g_page = PAGE_LIST;
    else                                g_page = PAGE_OVERVIEW;
    Rebuild ();
}

static void ScrollClick ( Button *button )
{
    if ( g_page != PAGE_LIST ) return;
    g_top += strcmp ( button->name, "ri_b5_up" ) == 0 ? -g_rows : g_rows;
    if ( g_top < 0 ) g_top = 0;
    Rebuild ();
}

RiMarketMonitor::RiMarketMonitor () {}
RiMarketMonitor::~RiMarketMonitor () {}

void RiMarketMonitor::Create ()
{
    if ( IsVisible () ) return;

    int screenw = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" );
    int screenh = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
    int paneltop = (int) ( 100.0 * ( ( screenw * PANELSIZE ) / 188.0 ) + 30 );
    int panelwidth = (int) ( screenw * PANELSIZE );

    g_h = screenh - paneltop - 70;
    g_x0 = screenw - panelwidth;
    g_y0 = paneltop + 3;
    g_w = panelwidth - 7;
    g_rows = ( g_h - 44 - 26 ) / ROW_H;
    if ( g_rows < 3 ) g_rows = 3;
    if ( g_rows > MAX_ROWS ) g_rows = MAX_ROWS;

    LocalInterfaceScreen::CreateHeight ( g_h );

    EclRegisterButton ( g_x0, g_y0, g_w, 15, UT ( "market.mon.title", "MARKET MONITOR" ), UT ( "market.mon.title_tip", "Close the market monitor" ), "ri_b5_title" );
    EclRegisterButtonCallback ( "ri_b5_title", TitleClick );

    EclRegisterButton ( g_x0, g_y0 + 20, g_w - 56, 15, "", UT ( "market.mon.page_tip", "Switch between the overview and the list, or go back" ), "ri_b5_page" );
    EclRegisterButtonCallbacks ( "ri_b5_page", textbutton_draw, PageClick, button_click, button_highlight );
    EclRegisterButton ( g_x0 + g_w - 52, g_y0 + 20, 24, 15, "^", UT ( "market.mon.up", "Earlier companies" ), "ri_b5_up" );
    EclRegisterButtonCallbacks ( "ri_b5_up", textbutton_draw, ScrollClick, button_click, button_highlight );
    EclRegisterButton ( g_x0 + g_w - 26, g_y0 + 20, 24, 15, "v", UT ( "market.mon.down", "Later companies" ), "ri_b5_down" );
    EclRegisterButtonCallbacks ( "ri_b5_down", textbutton_draw, ScrollClick, button_click, button_highlight );

    EclRegisterButton ( g_x0, g_y0 + g_h - 22, g_w, 15, "", "", "ri_b5_status" );
    EclRegisterButtonCallbacks ( "ri_b5_status", textbutton_draw, NULL, NULL, NULL );

    Rebuild ();
}

void RiMarketMonitor::Remove ()
{
    if ( !IsVisible () ) return;
    RemoveRows ();
    const char *names [] = { "ri_b5_title", "ri_b5_page", "ri_b5_up", "ri_b5_down", "ri_b5_status", NULL };
    for ( int i = 0; names [i]; ++i ) EclRemoveButton ( (char *) names [i] );
    LocalInterfaceScreen::Remove ();
}

// Prices move once a game hour; refresh when they have.
void RiMarketMonitor::Update ()
{
    if ( !IsVisible () ) return;
    if ( RiMarketHourNow () != g_shownHour ) Rebuild ();
}

bool RiMarketMonitor::IsVisible ()
{
    return EclGetButton ( "ri_b5_title" ) != NULL;
}

int RiMarketMonitor::ScreenID ()
{
    return SCREEN_RI_MARKET;
}

RI_REGISTER_LOCAL_SCREEN ( SCREEN_RI_MARKET, RiMarketMonitor );

static const RiHudButton kMarketButton = {
    "ri_b5_market", "Stock", "Market monitor: prices, movers and contract outlook",
    NULL, NULL, NULL, SCREEN_RI_MARKET, NULL, NULL, 45
};
RI_REGISTER_HUD_BUTTON ( kMarketButton );

// For the smoke test: every page with every company, without a click.
bool RiMarketMonitorSelfTest ( std::string &report )
{
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    li->RunScreen ( SCREEN_RI_MARKET );
    if ( !EclGetButton ( "ri_b5_title" ) ) { report += "market monitor did not open. "; return false; }

    RiMarket &m = RiMarketGet ();
    g_page = PAGE_OVERVIEW; Rebuild ();
    if ( !EclGetButton ( "ri_b5_graph" ) || !EclGetButton ( "ri_b5_label 5" ) ) { report += "market monitor overview is empty. "; return false; }
    g_page = PAGE_LIST; g_top = 0; Rebuild ();
    if ( !EclGetButton ( "ri_b5_label 0" ) ) { report += "market monitor list is empty. "; return false; }
    for ( int k = 0; k < m.NumCompanies (); ++k ) {
        OpenCompany ( m.GetCompany ( k )->name );
        if ( g_page != PAGE_DETAIL || !EclGetButton ( "ri_b5_label 3" ) ) { report += "market monitor detail failed. "; return false; }
    }
    g_page = PAGE_OVERVIEW; g_top = 0; g_company.clear ();
    li->RunScreen ( SCREEN_NONE );
    if ( EclGetButton ( "ri_b5_title" ) || EclGetButton ( "ri_b5_label 0" ) || EclGetButton ( "ri_b5_graph" ) ) { report += "market monitor left buttons behind. "; return false; }
    report += "market monitor OK. ";
    return true;
}
