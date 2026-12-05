// ReImagined (D2-a): standard ZIP reader for mod archives.
//
// The original bungle reader walks local file headers and only understands
// uncompressed entries, which is fine for the shipped .dat files but not for a
// mod zipped with Windows Explorer or 7-Zip. This reader uses the central
// directory and inflates deflated entries with zlib.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <string>
#include <vector>

#include <zlib.h>

#include "bungle.h"

namespace {

const unsigned long  ZIP_MAX_ENTRY_SIZE = 512UL * 1024UL * 1024UL;   // refuse anything larger (zip bombs, corrupt sizes)
const unsigned long  ZIP_MAX_ENTRIES    = 65535;

struct ZipEntry
{
    std::string   name;
    unsigned int  method;
    unsigned int  flags;
    unsigned long crc;
    unsigned long csize;
    unsigned long usize;
    unsigned long localoffset;
};

unsigned int Le16 ( const unsigned char *p ) { return p[0] | ( p[1] << 8 ); }
unsigned long Le32 ( const unsigned char *p ) { return (unsigned long) p[0] | ( (unsigned long) p[1] << 8 ) | ( (unsigned long) p[2] << 16 ) | ( (unsigned long) p[3] << 24 ); }

bool ReadAt ( FILE *f, long offset, void *buf, size_t len )
{
    if ( fseek ( f, offset, SEEK_SET ) != 0 ) return false;
    return fread ( buf, 1, len, f ) == len;
}

// Reads the central directory. Returns false if this is not a ZIP we can read.
bool ReadDirectory ( FILE *f, std::vector<ZipEntry> &entries, const char *label )
{
    if ( fseek ( f, 0, SEEK_END ) != 0 ) return false;
    long filesize = ftell ( f );
    if ( filesize < 22 ) return false;

    // The end-of-central-directory record is in the last 22 + 65535 bytes.
    long scan = filesize < 22 + 65535 ? filesize : 22 + 65535;
    std::vector<unsigned char> tail ( scan );
    if ( !ReadAt ( f, filesize - scan, &tail[0], scan ) ) return false;

    long eocd = -1;
    for ( long i = scan - 22; i >= 0; --i ) {
        if ( tail[i] == 'P' && tail[i+1] == 'K' && tail[i+2] == 5 && tail[i+3] == 6 ) { eocd = i; break; }
    }
    if ( eocd < 0 ) return false;

    const unsigned char *e = &tail[eocd];
    unsigned long count  = Le16 ( e + 10 );
    unsigned long cdsize = Le32 ( e + 12 );
    unsigned long cdoff  = Le32 ( e + 16 );
    if ( count == 0xFFFF || cdoff == 0xFFFFFFFFUL ) {
        printf ( "BUNGLE : %s is a ZIP64 archive, which is not supported\n", label );
        return false;
    }
    if ( count > ZIP_MAX_ENTRIES || cdoff + cdsize > (unsigned long) filesize ) return false;

    std::vector<unsigned char> cd ( cdsize + 1 );
    if ( cdsize > 0 && !ReadAt ( f, (long) cdoff, &cd[0], cdsize ) ) return false;

    unsigned long pos = 0;
    for ( unsigned long i = 0; i < count; ++i ) {
        if ( pos + 46 > cdsize ) return false;
        const unsigned char *h = &cd[pos];
        if ( Le32 ( h ) != 0x02014b50UL ) return false;
        ZipEntry ze;
        ze.flags       = Le16 ( h + 8 );
        ze.method      = Le16 ( h + 10 );
        ze.crc         = Le32 ( h + 16 );
        ze.csize       = Le32 ( h + 20 );
        ze.usize       = Le32 ( h + 24 );
        unsigned int namelen    = Le16 ( h + 28 );
        unsigned int extralen   = Le16 ( h + 30 );
        unsigned int commentlen = Le16 ( h + 32 );
        ze.localoffset = Le32 ( h + 42 );
        if ( pos + 46 + namelen > cdsize ) return false;
        ze.name.assign ( (const char *) h + 46, namelen );
        pos += 46 + namelen + extralen + commentlen;
        entries.push_back ( ze );
    }
    return true;
}

// Reads and (if needed) inflates one entry. Returns a new[] buffer of usize + 1 bytes.
char *ReadEntry ( FILE *f, const ZipEntry &ze, const char *label )
{
    if ( ze.flags & 1 ) {
        printf ( "BUNGLE : %s: skipping encrypted entry %s\n", label, ze.name.c_str () );
        return NULL;
    }
    if ( ze.method != 0 && ze.method != 8 ) {
        printf ( "BUNGLE : %s: skipping %s (compression method %u; use Deflate or Store)\n", label, ze.name.c_str (), ze.method );
        return NULL;
    }
    if ( ze.usize > ZIP_MAX_ENTRY_SIZE || ze.csize > ZIP_MAX_ENTRY_SIZE ) {
        printf ( "BUNGLE : %s: skipping %s (too large)\n", label, ze.name.c_str () );
        return NULL;
    }

    unsigned char lh[30];
    if ( !ReadAt ( f, (long) ze.localoffset, lh, 30 ) || Le32 ( lh ) != 0x04034b50UL ) {
        printf ( "BUNGLE : %s: bad local header for %s\n", label, ze.name.c_str () );
        return NULL;
    }
    long dataoffset = (long) ze.localoffset + 30 + Le16 ( lh + 26 ) + Le16 ( lh + 28 );

    std::vector<unsigned char> comp ( ze.csize + 1 );
    if ( ze.csize > 0 && !ReadAt ( f, dataoffset, &comp[0], ze.csize ) ) {
        printf ( "BUNGLE : %s: truncated data for %s\n", label, ze.name.c_str () );
        return NULL;
    }

    char *out = new char [ze.usize + 1];
    out[ze.usize] = '\0';

    if ( ze.method == 0 ) {
        if ( ze.csize != ze.usize ) { delete [] out; return NULL; }
        if ( ze.usize > 0 ) memcpy ( out, &comp[0], ze.usize );
    }
    else {
        z_stream zs;
        memset ( &zs, 0, sizeof(zs) );
        if ( inflateInit2 ( &zs, -MAX_WBITS ) != Z_OK ) { delete [] out; return NULL; }
        zs.next_in   = &comp[0];
        zs.avail_in  = (uInt) ze.csize;
        zs.next_out  = (Bytef *) out;
        zs.avail_out = (uInt) ze.usize;
        int r = inflate ( &zs, Z_FINISH );
        unsigned long produced = zs.total_out;
        inflateEnd ( &zs );
        if ( ( r != Z_STREAM_END && !( r == Z_BUF_ERROR && ze.usize == 0 ) ) || produced != ze.usize ) {
            printf ( "BUNGLE : %s: could not inflate %s\n", label, ze.name.c_str () );
            delete [] out;
            return NULL;
        }
    }

    unsigned long crc = crc32 ( 0L, Z_NULL, 0 );
    if ( ze.usize > 0 ) crc = crc32 ( crc, (const Bytef *) out, (uInt) ze.usize );
    if ( crc != ze.crc ) {
        printf ( "BUNGLE : %s: CRC mismatch in %s, skipped\n", label, ze.name.c_str () );
        delete [] out;
        return NULL;
    }
    return out;
}

std::string Normalise ( const std::string &s )
{
    std::string r = s;
    for ( size_t i = 0; i < r.size (); ++i ) {
        if ( r[i] == '\\' ) r[i] = '/';
        r[i] = (char) tolower ( (unsigned char) r[i] );
    }
    return r;
}

bool IsDirectory ( const std::string &name )
{
    return name.empty () || name[name.size () - 1] == '/' || name[name.size () - 1] == '\\';
}

}   // namespace

bool BglOpenZipArchive ( const char *zipfile, const char *apppath, const char *id )
{
    FILE *f = fopen ( zipfile, "rb" );
    if ( !f ) return false;

    std::vector<ZipEntry> entries;
    if ( !ReadDirectory ( f, entries, zipfile ) ) {
        fclose ( f );
        printf ( "BUNGLE : %s is not a readable ZIP archive\n", zipfile );
        return false;
    }

    for ( size_t i = 0; i < entries.size (); ++i ) {
        const ZipEntry &ze = entries[i];
        if ( IsDirectory ( ze.name ) ) continue;
        if ( ze.name.find ( ".." ) != std::string::npos ) {
            printf ( "BUNGLE : %s: skipping suspicious name %s\n", zipfile, ze.name.c_str () );
            continue;
        }
        std::string full = std::string ( apppath ? apppath : "" ) + ze.name;
        if ( full.size () >= 255 ) {
            printf ( "BUNGLE : %s: skipping %s (path too long)\n", zipfile, ze.name.c_str () );
            continue;
        }
        char *data = ReadEntry ( f, ze, zipfile );
        if ( !data ) continue;
        BglRegisterFile ( full.c_str (), data, (int) ze.usize, id );
    }

    fclose ( f );
    return true;
}

char *BglReadZipEntry ( const char *zipfile, const char *entryname, int *size )
{
    if ( size ) *size = 0;
    FILE *f = fopen ( zipfile, "rb" );
    if ( !f ) return NULL;

    std::vector<ZipEntry> entries;
    char *result = NULL;
    if ( ReadDirectory ( f, entries, zipfile ) ) {
        std::string want = Normalise ( entryname );
        for ( size_t i = 0; i < entries.size (); ++i ) {
            if ( Normalise ( entries[i].name ) == want ) {
                result = ReadEntry ( f, entries[i], zipfile );
                if ( result && size ) *size = (int) entries[i].usize;
                break;
            }
        }
    }
    fclose ( f );
    return result;
}
