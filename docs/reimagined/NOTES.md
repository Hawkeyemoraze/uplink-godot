# Notes and checklists (A5)

Code: `uplink/src/reimagined/notes/`. Tests: `tests/reimagined/test_notes.cpp` (`ri_a5_tests`).
Stored per agent in the save extension chunk (`A5.notes`). Local screen id `SCREEN_RI_NOTEPAD` (slot A5, 160).

- The **Notes** toolbar button opens the notebook in the right-hand panel.
- One **General** page plus one page per mission (keyed by employer, contact and description). Opening a
  mission and then Notes opens on that mission's page. Click the page bar to cycle; pages of finished or
  abandoned missions stay listed as "(old)". Nothing is deleted automatically.
- Every page is a list of lines (max 40, 110 characters, 100 pages in the book). Each line has a tick box,
  is editable in place, and has an `x` to remove it. So the same page works as free notes or as a checklist.
- **Add** appends the typed line. **Paste** appends the clipboard, one line per clipboard line (SDL
  clipboard). **+ Server** appends the name and address of the server you are connected to.
  **Clear ticked** removes ticked lines.
- Lines you blank out are dropped when the screen closes.

Counters for A10: `a5.lines_added`, `a5.pastes`, `a5.checklist_items_done`.
Later features (Script Daemon) can read pages through `reimagined/notes/notes.h`.
