// ReImagined (C6-b): the in-game manual's topics. No engine dependencies (unit tested in ri_c6_tests).
//
// Topics come from two places, merged by id in layer order (later layers replace earlier ones):
//   * data/manual/*.json   { "format": 1, "topics": [ { "id", "category", "title", "lines": [..], "remove": true } ] }
//   * a "manual": [ "line", ... ] field on a software or hardware row (data/software/*.json, data/hardware/*.json),
//     so a mod documents its own tool next to its definition. Software rows become topic "sw.<name>",
//     hardware rows "hw.<name>".
// Categories: "software", "hardware", "screen", "system" (a mod may use others; they are listed after these).

#ifndef _included_reimagined_manualdata_h
#define _included_reimagined_manualdata_h

#include <string>
#include <vector>

class RiJson;

struct RiManualTopic
{
    std::string id, category, title;
    std::vector<std::string> lines;
};

struct RiManualData
{
    std::vector<RiManualTopic> topics;
    const RiManualTopic *Find ( const std::string &id ) const;
};

void RiManualMergeFile ( const RiJson &root, const std::string &source, RiManualData &data, std::vector<std::string> &warnings );

// Categories in display order (the four standard ones first, then any others in the order met).
std::vector<std::string> RiManualCategories ( const RiManualData &data );
// Topic indexes of one category, sorted by title (case-insensitive).
std::vector<int> RiManualTopicsIn ( const RiManualData &data, const std::string &category );
// "Password_Breaker" -> "Password Breaker"; "HUD_IRC-Client" -> "HUD IRC-Client".
std::string RiManualTitleFromName ( const std::string &name );
// Word-wraps text lines to at most 'width' characters (no word is split unless it is longer than a line;
// an empty line stays empty).
void RiManualWrap ( const std::vector<std::string> &lines, size_t width, std::vector<std::string> &out );

#endif
