// ReImagined: agent actions shared by the game commands (cmd_agent.cpp) and the text bot
// (bot.cpp "run", bot_shop.cpp "shop" / "buy"), so both go through one implementation of the
// real game path (docs/reimagined/COMMANDS.md). Every call looks the player and its lists up
// again; nothing here keeps a pointer between calls. All of them are safe with no game running
// (they report nothing / not found).

#ifndef _included_reimagined_agent_ops_h
#define _included_reimagined_agent_ops_h

#include <string>
#include <vector>

// ---- gateway software and data ----

struct RiSoftwareItem
{
    int         index;          // data index in the gateway databank
    std::string title;
    float       version;
    int         size;           // memory slots
    bool        program;        // DATATYPE_PROGRAM, else data
    int         softwareType;   // SOFTWARETYPE_*
    int         encrypted;
    int         compressed;
    int         slot;           // first memory slot it occupies (the memory map)
};

// Gateway memory: total slots and slots in use. False with no game.
bool        RiAgentSoftware ( std::vector<RiSoftwareItem> &out, int *memoryTotal = 0, int *memoryUsed = 0 );
const char *RiSoftwareTypeName ( int softwareType );     // "crackers", "fileutil", ... ("none" for data)

enum RiRunResult { RI_RUN_OK, RI_RUN_NO_GAME, RI_RUN_NOT_OWNED, RI_RUN_NOT_PROGRAM, RI_RUN_REFUSED };
// Starts a program from gateway memory through the task manager, as the software menu does.
// version <= 0: the highest version owned. 'ran' gets the version started, 'pid' its task id.
// RI_RUN_REFUSED: the task manager did not start it (task limit, corrupted copy, unknown tool).
RiRunResult RiAgentRunSoftware ( const std::string &title, float version, float &ran, int *pid = 0 );

// ---- the Uplink software shop ----

struct RiShopVersion { int version; int cost; int size; };     // cost after the starting-city bonus
struct RiShopItem
{
    std::string title;
    int         softwareType;
    bool        owned;          // some version of it is in gateway memory
    std::vector<RiShopVersion> versions;
};
bool RiShopItems ( std::vector<RiShopItem> &out );

enum RiBuyResult { RI_BUY_OK, RI_BUY_NO_GAME, RI_BUY_NOT_FOR_SALE, RI_BUY_NO_MONEY, RI_BUY_NO_MEMORY, RI_BUY_NEEDS_UPGRADE };
// Pays and installs it the way the shop's Purchase button does (SWSalesScreenInterface::AcceptClick),
// HUD upgrades, bypassers and LAN tools included. version <= 0: the first version on sale.
// 'cost' and 'version' report what was bought; 'why' a developer message on failure.
RiBuyResult RiShopBuy ( const std::string &title, int &version, int &cost, std::string &why );

// ---- missions ----

enum RiReplyResult { RI_REPLY_OK, RI_REPLY_NO_GAME, RI_REPLY_NO_MISSION, RI_REPLY_NOT_OWNED, RI_REPLY_NO_CONTACT, RI_REPLY_NOT_ACCEPTED };
// Mails the mission's contact the way the Send Mail screen does: from PLAYER, the mission
// description in the body (that is how the employer recognises it) and a copy of gateway file
// 'attach' attached when given. The contact then reads the mail through Person::Update right
// away, the same code the world runs every tick, so the result is known on return: the employer
// pays, replies and the mission is removed, or replies why not. 'paid' = balance change.
// 'text' (optional) is the agent's own words, e.g. an answer the job asks for; the description is
// put in front of it unless it already holds it. 'file' (optional) is the gateway data index
// (software.list "index") of the copy to attach, for two files with the same title (an encrypted
// and a decrypted copy); with only a title, an unencrypted copy wins over an encrypted one.
RiReplyResult RiMissionReply ( int index, const std::string &attach, int &paid, std::string &employer,
                               const std::string &text = std::string (), int file = -1 );

// ---- mail ----

enum RiMailResult { RI_MAIL_OK, RI_MAIL_NO_GAME, RI_MAIL_NO_TO, RI_MAIL_NOT_OWNED };
struct RiMailOutcome
{
    bool             delivered = false;     // false: the mail server bounced it (unknown recipient)
    int              paid = 0;              // balance change
    std::vector<int> replies;               // indexes of new mail in the agent's inbox
    std::vector<int> missionsDone;          // indexes (before sending) of missions that left the list
    std::vector<int> missionsNew;           // indexes of missions that arrived (e.g. a story job)
};
// Sends a mail from the agent the way the Send Mail screen does (SendClick: To cut to the box size,
// from PLAYER, a copy of gateway file 'attach' attached). Story addresses (internal@ARC.net, ...),
// employers and the feature hooks in Message::Send all see it as the screen's mail. The recipient
// then reads it through Person::Update right away (the code World::Update runs each tick), so the
// replies, payment and mission changes are known on return.
// 'file' >= 0: that gateway data index (software.list "index"), whose title must be 'attach'
// when one is given; otherwise the copy titled 'attach', unencrypted first.
RiMailResult RiMailSend ( const std::string &to, const std::string &subject, const std::string &body,
                          const std::string &attach, RiMailOutcome &out, int file = -1 );

#endif
