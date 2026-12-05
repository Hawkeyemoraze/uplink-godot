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

## Mission hooks still needed (`missiongenerator.cpp`, not touched here)

* Resolve-a-host mission: give a host name instead of an IP in the briefing (the stable
  name is `RiWorldHostName ( Computer * )`); completing it = the target is in the player's links.
* Zone-edit missions: change or delete a record in Root A/B (`recordbank`, field `Address`),
  with the consequence that `DNS_Lookup` then resolves to the new address or "not found".
* Investigation missions can use Root B to find an unlisted LAN host.
