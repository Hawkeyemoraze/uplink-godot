// ReImagined (C3): Social Engineer tool. Phishing emails and pretext calls against a
// company's staff. Rules: reimagined/c3/serules.h. Same window as IPLookup plus a
// pretext button (cycles the template) and a channel button (email / phone).

#ifndef _included_socialengineer_h
#define _included_socialengineer_h

#include "interface/taskmanager/iplookup.h"

class SocialEngineer : public IPLookup
{
protected:
    int pretext;
    int channel;

    static void PretextClick ( Button *button );
    static void ChannelClick ( Button *button );
    static void PretextCaption ( int pretext, char *out, int outsize );
    void Names ( char *pretextname, char *channelname, int size );

public:
    SocialEngineer ();

    void Tick ( int n );
    void CreateInterface ();
    void RemoveInterface ();
    void ShowInterface ();
};

#endif
