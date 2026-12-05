/*

  ReImagined: Notes screen (task A5)

  A local screen in the right-hand panel (opened from the "Notes" toolbar
  button): one page per mission plus a general page, each a list of editable
  lines with tick boxes. Buttons: Add line, Paste (clipboard, one line per
  clipboard line), +IP (current server name and address), Clear done.

  */

#ifndef _included_reimagined_notepad_h
#define _included_reimagined_notepad_h

#include "interface/localinterface/localinterfacescreen.h"

class NotepadInterface : public LocalInterfaceScreen
{
public:
    NotepadInterface ();
    ~NotepadInterface ();

    void Create ();
    void Remove ();
    void Update ();
    bool IsVisible ();
    int  ScreenID ();
};

#endif
