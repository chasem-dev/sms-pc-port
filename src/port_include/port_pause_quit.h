#ifndef PORT_PAUSE_QUIT_H
#define PORT_PAUSE_QUIT_H

// The pause menu's QUIT GAME item picked (src/pause_quit.cpp, patch
// zzzzz-pause-items-01): the quit prompt opens over the paused game, as the quit
// key's does, and only its Quit ends the game. Headless, the game ends now.
void PauseQuitRequest();

#endif
