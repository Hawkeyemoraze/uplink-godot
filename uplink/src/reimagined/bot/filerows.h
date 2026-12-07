// ReImagined: the rows of a file server screen, shared by the text bot command "files" and the
// game command "remote.files" (docs/reimagined/COMMANDS.md), so both number rows the same way.
//
// On the file server screen the buttons ("fileserverscreen_file <row>") count free-space rows
// too, so a file's data index is not its row. Same walk as
// FileServerScreenInterface::GetInfoRowDisplayDataBank.

#ifndef _included_ri_filerows_h
#define _included_ri_filerows_h

#include <string>
#include <vector>

class DataBank;

struct RiFileRow
{
    int         row;            // the number to click (button = row - scroll offset)
    bool        free;           // a run of free memory, not a file
    int         dataIndex;      // -1 for free rows
    int         memory;         // first memory slot
    int         size;           // memory slots
    std::string title;          // "" for free rows
    bool        program;
    float       version;
    int         encrypted;
    RiFileRow () : row ( 0 ), free ( true ), dataIndex ( -1 ), memory ( 0 ), size ( 0 ), program ( false ), version ( 0 ), encrypted ( 0 ) {}
};

// Fills 'rows' (cleared first). A NULL bank gives no rows.
void RiFileRows ( DataBank *db, std::vector<RiFileRow> &rows );

#endif
