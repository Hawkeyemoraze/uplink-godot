/*

  ReImagined: persistent notes, per-mission pages and checklists (task A5)

  Data model only (no game dependencies, unit tested). Stored per agent in the
  save's extension chunk ("A5.notes").

  A notebook is a list of pages. Page "general" is always there; a mission gets
  its own page, keyed by employer, contact and description, the first time you
  write on it. Every page is a list of lines, each with a done flag, so the same
  widget is a free-form note (ignore the boxes) and a checklist (tick them).
  Pages of finished or abandoned missions are kept: nothing is deleted behind
  your back.

  */

#ifndef _included_reimagined_notes_h
#define _included_reimagined_notes_h

#include <string>
#include <vector>

#define RI_NOTES_PAGES_MAX      100
#define RI_NOTES_ITEMS_MAX      40
#define RI_NOTES_TEXT_MAX       110
#define RI_NOTES_TITLE_MAX      60

struct RiNoteItem
{
    std::string text;
    bool        done;
};

struct RiNotePage
{
    std::string             key;        // "general" or "m:<employer>|<contact>|<description>"
    std::string             title;      // shown in the page selector
    std::vector<RiNoteItem> items;
};

#define RI_NOTES_GENERAL_KEY "general"

std::string RiNotesMissionKey ( const char *employer, const char *contact, const char *description );

int         RiNotesPageCount ();
RiNotePage *RiNotesPageAt    ( int index );
RiNotePage *RiNotesFind      ( const char *key );
// Finds or creates (returns NULL if the notebook is full). title is used on creation.
RiNotePage *RiNotesGetPage   ( const char *key, const char *title );

// Appends a line (trimmed, cut to RI_NOTES_TEXT_MAX, control characters become spaces).
// Returns false if the page is full or the text is empty.
bool RiNotesAddItem    ( RiNotePage *page, const char *text, bool done = false );
bool RiNotesRemoveItem ( RiNotePage *page, int index );
int  RiNotesClearDone  ( RiNotePage *page );          // returns how many ticked lines were removed
// Splits pasted text into lines and appends them. Returns the number added.
int  RiNotesAddPasted  ( RiNotePage *page, const char *clipboard );

// Total non-empty lines and unticked lines on a page (for badges).
int  RiNotesOpenCount  ( const RiNotePage *page );

// Mission the player looked at most recently (so the Notes button opens its page).
void RiNotesSetFocus ( const char *key );
const std::string &RiNotesGetFocus ();

void RiNotesResetAll ();

#endif
