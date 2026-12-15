#ifndef PORT_CARD_OPTIONS_H
#define PORT_CARD_OPTIONS_H

// The memory card's options (platform/card/card_options.cpp), read by patch zzzzzzzzzzz-card-01:
// card_prompts (SMS_CARD_PROMPTS) and instant_saves (SMS_INSTANT_SAVES) in settings.txt, and the
// settings menu's Gameplay page (port_card_settings, port_settings.h).

#ifdef __cplusplus
extern "C" {
#endif

// 1: TCardLoad and TCardSave ask before making the save file and say "File created.", as retail.
int port_card_prompts(void);
// 1: TCardSave shows Saved as soon as the card is written, without retail's 300-frame hold.
int port_instant_saves(void);

#ifdef __cplusplus
}
#endif

#endif
