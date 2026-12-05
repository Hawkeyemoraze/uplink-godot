// ReImagined: B2 Security v2 puzzle rules. See puzzlelogic.h.

#include <stdlib.h>

#include <algorithm>

#include "reimagined/security/puzzlelogic.h"

// ---- RiRng -------------------------------------------------------------------

unsigned int RiRng::Next ()
{
    // xorshift32
    unsigned int x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

int RiRng::Range ( int n )
{
    if ( n <= 0 ) return 0;
    return (int) ( Next () % (unsigned int) n );
}

int RiRng::Between ( int lo, int hi )
{
    if ( hi < lo ) { int t = lo; lo = hi; hi = t; }
    return lo + Range ( hi - lo + 1 );
}


// ---- Lights-out --------------------------------------------------------------

void RiLightsOut::Init ( int newsize )
{
    if ( newsize < RI_LIGHTSOUT_MIN ) newsize = RI_LIGHTSOUT_MIN;
    if ( newsize > RI_LIGHTSOUT_MAX ) newsize = RI_LIGHTSOUT_MAX;
    size = newsize;
    lit.assign ( size * size, 0 );
}

bool RiLightsOut::Lit ( int x, int y ) const
{
    if ( x < 0 || y < 0 || x >= size || y >= size ) return false;
    return lit [y * size + x] != 0;
}

void RiLightsOut::SetLit ( int x, int y, bool on )
{
    if ( x < 0 || y < 0 || x >= size || y >= size ) return;
    lit [y * size + x] = on ? 1 : 0;
}

void RiLightsOut::Press ( int x, int y )
{
    if ( x < 0 || y < 0 || x >= size || y >= size ) return;
    static const int dx [5] = { 0, 1, -1, 0, 0 };
    static const int dy [5] = { 0, 0, 0, 1, -1 };
    for ( int i = 0; i < 5; ++i ) {
        int nx = x + dx[i], ny = y + dy[i];
        if ( nx >= 0 && ny >= 0 && nx < size && ny < size )
            lit [ny * size + nx] ^= 1;
    }
}

bool RiLightsOut::Solved () const
{
    for ( size_t i = 0; i < lit.size (); ++i )
        if ( lit[i] ) return false;
    return true;
}

int RiLightsOut::LitCount () const
{
    int n = 0;
    for ( size_t i = 0; i < lit.size (); ++i )
        if ( lit[i] ) ++n;
    return n;
}

void RiLightsOut::Scramble ( int presses, RiRng &rng )
{
    int cells = size * size;
    if ( cells == 0 ) return;
    if ( presses < 1 ) presses = 1;
    if ( presses > cells ) presses = cells;

    for ( int attempt = 0; attempt < 32; ++attempt ) {
        lit.assign ( cells, 0 );
        std::vector<int> order ( cells );
        for ( int i = 0; i < cells; ++i ) order[i] = i;
        for ( int i = cells - 1; i > 0; --i ) std::swap ( order[i], order[rng.Range ( i + 1 )] );
        for ( int i = 0; i < presses; ++i ) Press ( order[i] % size, order[i] / size );
        if ( !Solved () ) return;
    }
    Press ( 0, 0 );     // presses in the null space every time: guarantee something is lit
}

bool RiLightsOut::Solve ( std::vector<int> &presses ) const
{
    presses.clear ();
    const int n = size * size;
    if ( n == 0 ) return true;

    // Augmented matrix: row i = which presses toggle cell i, last column = cell lit.
    std::vector< std::vector<unsigned char> > m ( n, std::vector<unsigned char> ( n + 1, 0 ) );
    for ( int y = 0; y < size; ++y )
        for ( int x = 0; x < size; ++x ) {
            int cell = y * size + x;
            m[cell][cell] = 1;
            if ( x > 0 )        m[cell][cell - 1] = 1;
            if ( x < size - 1 ) m[cell][cell + 1] = 1;
            if ( y > 0 )        m[cell][cell - size] = 1;
            if ( y < size - 1 ) m[cell][cell + size] = 1;
            m[cell][n] = lit[cell];
        }

    std::vector<int> pivotcol;              // pivot column of each pivot row
    std::vector<bool> ispivot ( n, false );
    int row = 0;
    for ( int col = 0; col < n && row < n; ++col ) {
        int sel = -1;
        for ( int r = row; r < n; ++r ) if ( m[r][col] ) { sel = r; break; }
        if ( sel < 0 ) continue;
        std::swap ( m[sel], m[row] );
        for ( int r = 0; r < n; ++r )
            if ( r != row && m[r][col] )
                for ( int c = col; c <= n; ++c ) m[r][c] ^= m[row][c];
        pivotcol.push_back ( col );
        ispivot[col] = true;
        ++row;
    }
    for ( int r = row; r < n; ++r )
        if ( m[r][n] ) return false;        // inconsistent

    std::vector<int> freecols;
    for ( int c = 0; c < n; ++c ) if ( !ispivot[c] ) freecols.push_back ( c );

    // Try every assignment of the free variables (capped) and keep the lightest.
    int nfree = (int) freecols.size ();
    if ( nfree > 16 ) nfree = 16;
    std::vector<unsigned char> best;
    int bestweight = n + 1;
    for ( unsigned long mask = 0; mask < ( 1ul << nfree ); ++mask ) {
        std::vector<unsigned char> x ( n, 0 );
        for ( int f = 0; f < nfree; ++f ) x[freecols[f]] = ( mask >> f ) & 1;
        for ( int r = 0; r < row; ++r ) {
            unsigned char v = m[r][n];
            for ( int f = 0; f < (int) freecols.size (); ++f )
                if ( m[r][freecols[f]] && x[freecols[f]] ) v ^= 1;
            x[pivotcol[r]] = v;
        }
        int w = 0;
        for ( int i = 0; i < n; ++i ) w += x[i];
        if ( w < bestweight ) { bestweight = w; best = x; }
    }
    for ( int i = 0; i < n; ++i ) if ( best[i] ) presses.push_back ( i );
    return true;
}


// ---- Progression lock --------------------------------------------------------

const std::vector<std::string> &RiSequenceRuleNames ()
{
    static std::vector<std::string> names;
    if ( names.empty () ) {
        names.push_back ( "arithmetic" );
        names.push_back ( "geometric" );
        names.push_back ( "fibonacci" );
        names.push_back ( "alternating" );
        names.push_back ( "squares" );
        names.push_back ( "increasing_step" );
        names.push_back ( "primes" );
        names.push_back ( "double_plus" );
    }
    return names;
}

bool RiIsSequenceRule ( const std::string &rule )
{
    const std::vector<std::string> &n = RiSequenceRuleNames ();
    return std::find ( n.begin (), n.end (), rule ) != n.end ();
}

static long NthPrime ( int i )
{
    static const long p [] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97 };
    int count = (int) ( sizeof ( p ) / sizeof ( p[0] ) );
    if ( i < 0 ) i = 0;
    if ( i >= count ) i = count - 1;
    return p[i];
}

bool RiMakeSequence ( const std::string &rule, int difficulty, RiRng &rng, RiSequence &out )
{
    int d = difficulty < 1 ? 1 : difficulty > 5 ? 5 : difficulty;
    long t [RI_SEQUENCE_SHOWN + 1];
    const int N = RI_SEQUENCE_SHOWN + 1;

    if ( rule == "arithmetic" ) {
        long a = rng.Between ( 1, 10 * d );
        long s = rng.Between ( 2, 4 + 3 * d );
        if ( d >= 3 && rng.Range ( 3 ) == 0 ) { a += 6 * s; s = -s; }
        for ( int i = 0; i < N; ++i ) t[i] = a + i * s;
    }
    else if ( rule == "geometric" ) {
        long a = rng.Between ( 1, 2 + d );
        long r = rng.Between ( 2, d >= 3 ? 4 : 3 );
        t[0] = a;
        for ( int i = 1; i < N; ++i ) t[i] = t[i - 1] * r;
    }
    else if ( rule == "fibonacci" ) {
        t[0] = rng.Between ( 1, 3 + 2 * d );
        t[1] = rng.Between ( 1, 3 + 2 * d );
        for ( int i = 2; i < N; ++i ) t[i] = t[i - 1] + t[i - 2];
    }
    else if ( rule == "alternating" ) {
        long a = rng.Between ( 1, 10 * d ), b = rng.Between ( 1, 10 * d );
        long sa = rng.Between ( 1, 3 + 2 * d ), sb = rng.Between ( 1, 3 + 2 * d );
        if ( sb == sa ) sb = sa + 1 + rng.Range ( 3 );
        if ( d >= 4 && rng.Range ( 2 ) == 0 ) { b += 4 * sb; sb = -sb; }
        for ( int i = 0; i < N; ++i ) t[i] = ( i % 2 == 0 ) ? a + ( i / 2 ) * sa : b + ( i / 2 ) * sb;
    }
    else if ( rule == "squares" ) {
        long k = rng.Between ( 1, 3 + d ), c = rng.Between ( -3, 5 * d );
        for ( int i = 0; i < N; ++i ) t[i] = ( k + i ) * ( k + i ) + c;
    }
    else if ( rule == "increasing_step" ) {
        long a = rng.Between ( 1, 10 * d ), s0 = rng.Between ( 1, 3 + d ), e = rng.Between ( 1, 1 + d );
        for ( int i = 0; i < N; ++i ) t[i] = a + i * s0 + e * ( (long) i * ( i - 1 ) / 2 );
    }
    else if ( rule == "primes" ) {
        int k = rng.Between ( 0, 3 + 2 * d );
        long c = rng.Between ( 0, 5 * d );
        for ( int i = 0; i < N; ++i ) t[i] = NthPrime ( k + i ) + c;
    }
    else if ( rule == "double_plus" ) {
        long add = rng.Between ( 1, 2 + d );
        t[0] = rng.Between ( 1, 3 + d );
        for ( int i = 1; i < N; ++i ) t[i] = t[i - 1] * 2 + add;
    }
    else {
        return false;
    }

    out.rule = rule;
    for ( int i = 0; i < RI_SEQUENCE_SHOWN; ++i ) out.shown[i] = t[i];
    out.answer = t[RI_SEQUENCE_SHOWN];

    // Distractors: plausible wrong continuations first, then near misses.
    long last = t[RI_SEQUENCE_SHOWN - 1];
    long lastdiff = last - t[RI_SEQUENCE_SHOWN - 2];
    long ansdiff = out.answer - last;
    std::vector<long> pool;
    pool.push_back ( last + lastdiff );                 // "it's just arithmetic"
    pool.push_back ( out.answer + ( ansdiff - lastdiff ) );
    pool.push_back ( out.answer + lastdiff );
    pool.push_back ( last * 2 );
    for ( int i = (int) pool.size () - 1; i > 0; --i ) std::swap ( pool[i], pool[rng.Range ( i + 1 )] );
    static const long near [] = { 1, -1, 2, -2, 3, -3, 4, -4 };
    for ( int i = 0; i < 8; ++i ) pool.push_back ( out.answer + near[i] );

    std::vector<long> picked;
    for ( size_t i = 0; i < pool.size () && (int) picked.size () < RI_SEQUENCE_CHOICES - 1; ++i ) {
        long v = pool[i];
        if ( v == out.answer ) continue;
        if ( v < -9999 || v > 999999 ) continue;
        if ( std::find ( picked.begin (), picked.end (), v ) != picked.end () ) continue;
        picked.push_back ( v );
    }
    picked.push_back ( out.answer );
    for ( int i = (int) picked.size () - 1; i > 0; --i ) std::swap ( picked[i], picked[rng.Range ( i + 1 )] );
    for ( int i = 0; i < RI_SEQUENCE_CHOICES; ++i ) {
        out.choices[i] = picked[i];
        if ( picked[i] == out.answer ) out.correct = i;
    }
    return true;
}
