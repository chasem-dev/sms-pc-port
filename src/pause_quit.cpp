// Port: the pause menu's QUIT GAME item picked (port_pause_quit.h).
#include <dolphin/os.h>
#include <stdlib.h>

#include "port_pause_quit.h"

extern "C" __attribute__((weak)) int GXPC_RequestQuit(void);

void PauseQuitRequest()
{
	OSReport("[pause] QUIT GAME picked\n");
	if (!(GXPC_RequestQuit && GXPC_RequestQuit()))
		exit(0);
}
