#ifndef PORT_PAUSE_ITEM_ART_H
#define PORT_PAUSE_ITEM_ART_H

// The pictures of the pause menu's OPTIONS and QUIT GAME items
// (src/pause_item_art.cpp), which the pause menu lays out and drives (patch
// zzzzz-pause-items-01).

struct ResTIMG;

enum PauseItemArtKind { PAUSE_ITEM_OPTIONS, PAUSE_ITEM_QUIT_GAME, PAUSE_ITEM_ART_COUNT };

// The item's word in the menu's lettering. QUIT GAME is made from the game's
// own letters, OPTIONS is the file select's word restyled (a texture pack's,
// at its resolution, when it has them); with a language pack, QUIT GAME is
// that language's QUIT from the file select, restyled the same way.
// *layoutWidth is its width in the disc's pixels, which the menu's pictures
// are laid out in. Each is made once and kept for the session; null when the
// disc has no letters for it (and the menu then has no such item).
const ResTIMG* PauseItemArt(PauseItemArtKind kind, int* layoutWidth);

#endif
