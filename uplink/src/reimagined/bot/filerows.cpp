// ReImagined: file server rows shared by the bot "files" command and "remote.files" (filerows.h).

#include "reimagined/bot/filerows.h"

#include "world/computer/databank.h"

#include "mmgr.h"

static void FreeRow ( std::vector<RiFileRow> &rows, int &row, int memory, int size )
{
    RiFileRow r;
    r.row = row++;
    r.memory = memory;
    r.size = size;
    rows.push_back ( r );
}

void RiFileRows ( DataBank *db, std::vector<RiFileRow> &rows )
{
    rows.clear ();
    if ( !db ) return;
    int memorySize = db->GetSize (), row = 0, lastEnd = -1;
    Data *lastData = NULL;
    for ( int m = 0; m < memorySize && db->GetDataSize () > 0; ++m ) {
        int di = db->GetDataIndex ( m );
        Data *d = db->GetDataFile ( di );
        if ( !d || d == lastData ) continue;
        int gapFrom = lastEnd == -1 ? 0 : lastEnd;
        if ( m > gapFrom ) FreeRow ( rows, row, gapFrom, m - gapFrom );
        RiFileRow r;
        r.row = row++;
        r.free = false;
        r.dataIndex = di;
        r.memory = m;
        r.size = d->size;
        r.title = d->title;
        r.program = d->TYPE == DATATYPE_PROGRAM;
        r.version = d->version;
        r.encrypted = d->encrypted;
        rows.push_back ( r );
        lastEnd = m + d->size;
        lastData = d;
    }
    if ( lastEnd != -1 && memorySize > lastEnd ) FreeRow ( rows, row, lastEnd, memorySize - lastEnd );
    if ( row == 0 && memorySize > 0 ) FreeRow ( rows, row, 0, memorySize );
}
