# Saved routes and remembered logins (A4)

Code: `uplink/src/reimagined/routes/`. Tests: `tests/reimagined/test_routes.cpp` (`ri_a4_tests`).
Data is per agent, in the save's extension chunk (`A4.routes`, `A4.creds`). No vanilla `Save()/Load()` changed.

## Routes

- World map (large): **Routes** opens the panel, **Redial** rebuilds the route of your last connection and dials it.
  The toolbar also gets a **Redial** button whenever you are offline and have a last route.
- The panel lists named routes (up to 40, up to 30 hops): `Load` puts one into your connection, `Connect`
  loads and dials, `Remove` asks first. Type a name and `Save current` stores the route you built on the
  map (an existing name asks before replacing).
- A route is refused, with a message, if a server on it no longer exists or you are already connected.
- The vanilla one-slot Save/Load buttons on the map still work.
- The last route is recorded by `Connection::Connect` for the player's connection.

## Remembered logins

- A password screen that opens, or a user id login that succeeds, remembers the working login for that
  server (newest first, 6 per server). Passwords found with Password Breaker are remembered too.
- Password and user id screens show a **Remembered logins** list under the vanilla "Known Access Codes".
  One click on a password entry fills the box and the screen proceeds; on a user id screen it fills name and
  code and presses Proceed.

## Lifetime counters

`a4.connections`, `a4.longest_route`, `a4.routes_saved`, `a4.routes_connected`, `a4.reconnects`,
`a4.credentials_remembered`.

## For code

`RiRouteReconnectLastQuiet ( err )` and `RiRouteConnectNamed ( name, err )` in `routes_game.h` do what the
Redial and Connect buttons do, but return the refusal as text instead of a message box (used by the Script Daemon).
