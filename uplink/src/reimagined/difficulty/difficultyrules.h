// ReImagined (C6): difficulty presets, knob limits and lowering. No engine dependencies
// (unit tested in ri_c6_tests).
//
// data/difficulty/*.json defines knobs (id, min, max, default, which direction is harder)
// and presets (id, label, rank, values). Files merge by id; a mod may add knobs and presets.
// The "agent" preset is the vanilla game: every multiplier 1.0, every addend 0.

#ifndef _included_reimagined_difficultyrules_h
#define _included_reimagined_difficultyrules_h

#include <map>
#include <string>
#include <vector>

class RiJson;

struct RiDiffKnobDef
{
    RiDiffKnobDef () : minValue ( 0.25f ), maxValue ( 2.0f ), defaultValue ( 1.0f ), step ( 0.05f ), harderIsHigher ( true ) {}
    std::string id, label, key;         // key: localization key of the label
    float minValue, maxValue, defaultValue, step;
    bool  harderIsHigher;               // false for knobs like "payment" where a smaller number is harder
};

struct RiDiffPresetDef
{
    RiDiffPresetDef () : rank ( 1 ) {}
    std::string id, label;
    int rank;                           // order for lowering and for the "difficulty" condition (story 0, agent 1, ...)
    std::map<std::string, float> values;
};

typedef std::map<std::string, float> RiDiffTable;      // every knob that differs from nothing: a full table

struct RiDiffData
{
    std::vector<RiDiffKnobDef>   knobs;
    std::vector<RiDiffPresetDef> presets;

    const RiDiffKnobDef   *FindKnob   ( const std::string &id ) const;
    const RiDiffPresetDef *FindPreset ( const std::string &id ) const;
};

// Merges one data file ({ "format": 1, "knobs": {...}, "presets": [...] }). Messages go to 'warnings'.
void RiDiffDataMerge ( const RiJson &root, const std::string &source, RiDiffData &data, std::vector<std::string> &warnings );

float RiDiffClampKnob ( const RiDiffData &data, const std::string &knob, float value );    // into [min, max], snapped to 'step' for sliders is the UI's job

// The full table for a preset: every knob's default, overlaid with the preset's values, clamped.
// Unknown preset: the agent table.
RiDiffTable RiDiffResolve ( const RiDiffData &data, const std::string &presetId );
// Applies "knob = value" over a table (Custom), clamped. Unknown knobs are ignored.
void RiDiffApplyCustom ( const RiDiffData &data, RiDiffTable &table, const std::map<std::string, float> &values );

// Lowering. A table is "no harder than" another when every knob is at most as hard in the
// direction the knob defines.
bool RiDiffNoHarder ( const RiDiffData &data, const RiDiffTable &a, const RiDiffTable &b );
// The preset to move to when the player lowers difficulty: the next lower rank for a preset, the
// hardest preset that is no harder than the table (below it) for Custom. "" when already lowest.
std::string RiDiffLowerTarget ( const RiDiffData &data, const std::string &presetId, const RiDiffTable &table );
// Rank used by the "difficulty" condition: the preset's rank, or for Custom the rank of the
// hardest preset the table is at least as hard as (0 if none).
int RiDiffRank ( const RiDiffData &data, const std::string &presetId, const RiDiffTable &table );

// A security level moved by 'add' and kept between 1 and 5 (a level of 0 or less is left alone).
int RiDiffSecurityLevel ( int level, int add );

// ---- save/profile text for the custom table: "knob value" per line -----------------------------------
std::string RiDiffTableToText ( const RiDiffTable &t );
void        RiDiffTableFromText ( const std::string &text, std::map<std::string, float> &out );

#endif
