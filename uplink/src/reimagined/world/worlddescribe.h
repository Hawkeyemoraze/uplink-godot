// ReImagined (phase 2): plain-text descriptions of computers and companies for comparing worlds.
// See worlddescribe.cpp and docs/reimagined/MODDING.md ("Vanilla servers in data").

#ifndef _included_reimagined_worlddescribe_h
#define _included_reimagined_worlddescribe_h

#include <string>

class Computer;

std::string RiWorldDescribeComputer ( Computer *comp );
std::string RiWorldDescribeCompany  ( const char *name );   // the company, its computers, its contact addresses
std::string RiWorldDescribeFixed    ();                     // every hand-made vanilla company (kRiFixedCompanies)
std::string RiWorldDescribeAll      ();                     // every company and computer of the world (server templates, phase 2)
std::string RiWorldDescribePeople   ();                     // every person of the world (phase 2, story companies)

extern const char *const kRiFixedCompanies [];

#endif
