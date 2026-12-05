# Tool window behaviour (A8)

The task manager's tool windows (Password Breaker, Log Deleter, Trace Tracker,
Tutorial …) are groups of Eclipse buttons. They now behave like windows:

- **Click to front:** a click on any part of a tool window raises the whole window.
- **Drag from anywhere:** hold the left button on any part that is not a text
  field or a press-driven control (scroll bar, slider) and move at least 5 pixels:
  the window follows, keeping the grab point under the pointer. Releasing drops it
  and is not treated as a click.
- **Plain clicks are unchanged:** a click on the border still picks the program up
  to use it on a target (it follows the pointer; right click puts it down), Close
  still closes, and so on.
- Tools that could never be moved (Password Breaker, Dictionary Hacker, IP Lookup,
  IP Probe, Defrag) can now be dragged too.

## Where the code is

- `uplink/src/reimagined/ui/windowdrag.cpp`: finds the buttons of the window under
  the mouse, raises and moves them. Called from the mouse handlers in
  `uplink/src/app/opengl.cpp`.
- `lib/eclipse`: `EclStartRecording` / `EclStopRecording` (run a call that would
  move or raise buttons and only collect their names), `EclGetNumButtons`,
  `EclGetButtonAtIndex`, `EclMoveButtonBy`, `Button::HasMouseDownFunction`.

## For new tools

Implement `MoveTo` so that it positions and raises **every** button of the window
(all existing tools do). `windowdrag` records one `MoveTo` call to learn which
buttons belong to the window, so nothing else is needed. Name the buttons
`"<tool>_<part> <pid>"` as usual. A tool without `MoveTo` has to be added to
`nameprefixes` in `windowdrag.cpp`.
