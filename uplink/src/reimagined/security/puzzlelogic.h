/*

  ReImagined: B2 Security v2, puzzle rules without any UI.

  Pure C++ (no game headers) so tests/reimagined can check it standalone.

  Lights-out ("VDPIN" lattice)
      A square grid of lights. Pressing a cell toggles it and its four
      neighbours. The lock opens when every light is off. Puzzles are made by
      pressing random cells on a dark grid, so they always have a solution.
      Solve() finds the solution with the fewest presses (Gaussian elimination
      over GF(2), then the cheapest choice in the null space).

  Progression lock
      A row of numbers following a hidden rule; the player picks the next
      number out of four candidates. Rules are named so data files can choose
      which ones a system uses (see RiSequenceRuleNames).

  */

#ifndef _included_reimagined_puzzlelogic_h
#define _included_reimagined_puzzlelogic_h

#include <string>
#include <vector>

// Small deterministic generator, so puzzles can be reproduced in tests.
struct RiRng
{
    unsigned int state;
    explicit RiRng ( unsigned int seed = 1 ) : state ( seed ? seed : 0x9E3779B9u ) {}
    unsigned int Next ();
    int Range ( int n );                   // 0 .. n-1 (0 when n <= 0)
    int Between ( int lo, int hi );        // lo .. hi inclusive
};


// ---- Lights-out --------------------------------------------------------------

#define RI_LIGHTSOUT_MIN    3
#define RI_LIGHTSOUT_MAX    8

class RiLightsOut
{
public:
    RiLightsOut () : size ( 0 ) {}

    void Init ( int size );                        // clamps to MIN..MAX, all lights off
    int  Size () const { return size; }
    bool Lit ( int x, int y ) const;
    void SetLit ( int x, int y, bool on );
    void Press ( int x, int y );                   // toggles the cell and its neighbours
    bool Solved () const;                          // all lights off
    int  LitCount () const;

    // Presses 'presses' distinct random cells (at least 1, at most size*size).
    // Retries until the grid is not already solved.
    void Scramble ( int presses, RiRng &rng );

    // Cells (y*size + x) to press to turn every light off, fewest presses first
    // choice. Returns false only if the grid has no solution (cannot happen
    // for scrambled grids).
    bool Solve ( std::vector<int> &presses ) const;

private:
    int size;
    std::vector<unsigned char> lit;
};


// ---- Progression lock --------------------------------------------------------

#define RI_SEQUENCE_SHOWN       5       // numbers shown before the gap
#define RI_SEQUENCE_CHOICES     4       // candidates offered for the gap

struct RiSequence
{
    std::string rule;
    long shown [RI_SEQUENCE_SHOWN];
    long answer;
    long choices [RI_SEQUENCE_CHOICES];
    int  correct;                          // index into choices
};

// Rule names understood by RiMakeSequence, in a fixed order.
const std::vector<std::string> &RiSequenceRuleNames ();
bool RiIsSequenceRule ( const std::string &rule );

// Builds a sequence with the given rule. difficulty 1..5 widens the numbers.
// Returns false for an unknown rule.
bool RiMakeSequence ( const std::string &rule, int difficulty, RiRng &rng, RiSequence &out );

#endif
