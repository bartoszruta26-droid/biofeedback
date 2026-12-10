# Outline card menu modernization — MENU-015

Baseline 0c300eafcc156403c63606a97ac29deea7ce5e0f. Session Start/Stop/Pause/Previous/Next were hidden behind a settings tab. Graph presentation controls crowded the graph toolbar; the video command could be enabled with no readable file. Clear erased the buffered trace immediately, and the CSV export read the live graph after a modal file dialog.

Changes: permanent session control strip above the workspace; graph range, scale and grid/value controls in a dedicated settings tab; only export and clear remain near the graph. Guard clear during active outline sessions and require confirmation, with a second context check after the dialog. Export a fixed snapshot using atomic file replacement and clear labels; reject unavailable local videos and use absolute local paths. Fix the manual scale boundary when minimum reaches the maximum spin-box bound. Actual widget regression exercises the visible control strip, time range and scale, empty video availability and Start/Pause/Resume/finish state changes. No change to clinical protocol, patient repository or game implementation.

Remaining: runtime confirmation/export dialogs, video launch on real platforms, clinical-session context boundaries, graph buffer provenance, accessible visual testing and full Qt6 acceptance.
