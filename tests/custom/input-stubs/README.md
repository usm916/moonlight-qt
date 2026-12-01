# Isolated SDL input tests

`cursor.pro` compiles the production `input.cpp` and `keyboard.cpp` with SDL.
These headers replace unrelated preferences, host discovery, controller mapping downloads,
and stream/overlay services so the tests never load personal settings or contact a host.
Session actions and network keyboard/text sends abort if reached unexpectedly.
Cursor visibility, capture state, key-combination matching, and preference-driven
initialization all run through the production code and real SDL cursor API.
