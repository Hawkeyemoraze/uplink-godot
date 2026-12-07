
/*
    Scroll box object
    and functions

  */


#ifndef _included_scrollbox_h
#define _included_scrollbox_h

#include "tosser.h"
#include "reimagined/text/ristring.h"	// ReImagined


#define SIZE_SCROLLBOX_NAME     64


class ScrollBox
{

public:

    RiString name;	// ReImagined: was char [SIZE_SCROLLBOX_NAME]
    int x;
    int y;
    int w;
    int h;

    int numItems;
    int windowSize;
    int currentIndex;

protected:

    void (*callback) ( const char *, int );   // Function callback for when value is changed	// ReImagined: const

public:

    ScrollBox();
    ~ScrollBox();

    void SetName            ( const char *newname );		// ReImagined: const
    void SetDimensions      ( int newx, int newy, int neww, int newh );
    void SetNumItems        ( int newNumItems );
    void SetWindowSize      ( int newWindowSize );
    void SetCurrentIndex    ( int newCurrentIndex );
    void SetCallback        ( void (*newcallback) (const char *, int) );		// ReImagined: const

protected:

    // Interface related stuff

	bool interfaceCreated;

    void CreateInterface ();
    void RemoveInterface ();
    void UpdateInterface ();
    bool IsInterfaceVisible ();

    void ScrollUp ();
    void ScrollDown ();

    static void ClickScrollUp       ( Button *button );
    static void ClickScrollDown     ( Button *button );
    static void ClickScrollBar      ( Button *button );
    static void MouseDownScrollBar  ( Button *button );
    static void MouseMoveScrollBar  ( Button *button );
    static void DrawScrollBar       ( Button *button, bool highlighted, bool clicked );

public:

    // These manage the set of all scroll boxes in existence

    static void CreateScrollBox ( char *name, 
                                  int x, int y, int w, int h,
                                  int numItems, int windowSize, int currentIndex,
                                  void (*callback)(const char *, int) = NULL );		// ReImagined: const

    static void RemoveScrollBox ( char *name );
    static ScrollBox *GetScrollBox ( char *name );
    static LList <ScrollBox *> scrollBoxes;

    // Grabbing stuff

    static char currentGrab [256];
    static void GrabScrollBar   ( char *name );
    static void UnGrabScrollBar ();
    static bool IsGrabInProgress ();
    static void UpdateGrabScroll ();

};



#endif

