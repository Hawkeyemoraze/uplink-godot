# DNS mechanics (B8, tool half)

## DNS Lookup tool

Software `DNS_Lookup` (`uplink/src/reimagined/taskmanager/dnslookup.cpp`, rules in
`dnsrules.cpp`), sold in the shop like IP Lookup. Type a host name (for example
`www.acme-systems.net`) or a system name, press go: the tool searches the host
records of the DNS root servers (`uplink/content/data/servers/dns.json`) and adds the
system to the player's links.

| Version | Asks | Finds |
|---|---|---|
| V1 | DNS Root Server A | public (InterNIC-listed) systems |
| V2 | Root A, then Root B | also unlisted systems such as LANs |

Case, `http://`, spaces and a trailing `/` or `.` are ignored. Unknown names show
"Host not found". Records exist only for computers present when the world was
generated (see MODDING.md, `computer_records`). It is a one-shot tool like IP Lookup.
Strings: `reimagined.b8.dns_*`.

## Phones (voice screens)

`reimagined/world/phonerules.cpp`: a person in jail never answers (long ring, "No answer",
"Line forwarded to a detention facility"); a dead person's number is disconnected
(two or three rings, "This number is not in service"). Strings: `reimagined.b8.phone_*`.

## DNS missions (B8, mission half)

Code: `uplink/src/reimagined/missions/dnsmissions.cpp`, rows in `data/missions/base.json`
(mission registry, see MISSIONS.md). Strings: `missions.b8.*`.

| Kind | Contract | Done when |
|---|---|---|
| `dns_steal`, `dns_destroy` | Steal or delete a file on an internal system named only by host name (`internal.<company>.net`); no address, no link. | Vanilla steal/destroy check. |
| `dns_redirect` | Point a rival's `www.` host record at the employer's public server, on Root A (or Root B, 30%). | The record's `Address` equals the employer's server IP when you mail the employer. |
| `dns_blackout` | Break a rival's `www.`/`bank.` host record so the name stops resolving. | The record's `Address` no longer leads to a system (or the record is gone). |

Edits are made on the root server's Host records screen (Commit). DNS Lookup reads the
same records, so after a redirect the name resolves to the new address, and after a
blackout it answers "Host not found". Zone edits use mission TYPEs from the B8 slot
(`RI_MISSIONTYPE_FIRST(RI_SLOT_B8)` + 0 and + 1). NPC agents don't take them.

| `dns_lan` | Investigation: steal from a private network (LAN) named only by host name and listed only in the master zone on Root B, so DNS Lookup V1 and Root A don't know it. | Vanilla steal check. |
