# Social Engineer (C3)

Software `Social_Engineer` (`uplink/src/reimagined/taskmanager/socialengineer.cpp`; rules and
state in `reimagined/c3/serules.cpp`, engine side in `reimagined/c3/segame.cpp`). The IP Lookup
window plus two buttons above it: the **cover story** (click to cycle) and the **channel**
(phishing email or phone call). Type a company name and press go.

| Cover story | Appeals to |
|---|---|
| IT helpdesk | helpful staff |
| HR survey | curious staff |
| Executive request | deferential staff |
| Courier delivery | trusting staff |

Every company has a stable **profile** (those four traits, 20..80, from its name), so the
same company is always soft on the same story. Chance of success: 10 + trait/2, +10 on the
phone, +5 per tool tier, -10 per point of the company's suspicion, clamped to 5..90 %.

* **Win:** the staff reply with a login of the company (a mail from "<company> staff"; the
  system's address goes to your links). V1 gets low-privilege accounts (security 3 or more where
  they exist), V2 mid-level, V3 up to administrator.
* **Fail:** the company gets suspicious. 1 point: nothing. 2: it changes all its access codes
  (earlier logins stop working) and mails a security alert. 3 or more: alert, it will not respond
  to further attempts. Suspicion fades by 1 point every 2 game days.
* Unknown companies, Uplink and the player are not targets.

State persists in extension chunk `C3.se`. Strings: `reimagined.c3.se_*`. Mission hooks (get a
login out of a named company by pretext) belong in `missiongenerator.cpp`, not touched here.
