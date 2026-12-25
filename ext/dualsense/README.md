# ext/dualsense: the DualSense FLUDD trigger

On a DualSense (PlayStation 5) controller, R2 moves freely until it reaches a resistance point while it is FLUDD's trigger. Push through the resistance to click the GameCube trigger for stationary spraying.

Off by default; SMS Launcher sets it from Settings → Controls, and the game's settings menu has it under Controls (DualSense FLUDD Trigger).

| Variable | What it does |
| --- | --- |
| `SMS_FLUDD_TRIGGER=n` | the strength of the resistance point, in percent of the controller's strongest (25, 50, 75, 100); 0 or unset is off |

The resistance starts at firmware zone 4 and releases at zone 7. The game's full-press input threshold is 90% of the SDL trigger axis, tuned separately because the physical effect and reported axis do not align exactly. Before that point, R2 fills the analog-only range for spraying on the move. With the setting off, or on other controllers, the normal trigger behavior is unchanged. Keyboard and R_SOFT bindings keep their normal behavior.

## How

- This extension sets `port_fludd_trigger_ready` (platform/pad) while Mario has FLUDD (`MARIO_FLAG_HAS_FLUDD` on `gpMarioOriginal`) and his stage is running, from its `afterMovement` and `frame` hooks: a stage tick moved with the director playing (state 4). Movies, the title and file select run no movement ticks, and the pause menu (state 5) isn't playing, so they let the trigger go.
- `PADRead` asks for the resistance while that is so, the window has focus, no menu has the input, and R is bound to R2 (`PAD_RT`, the default); otherwise it asks for none.
- The GX layer (`sms_gx_fludd_trigger`) sends the DualSense's adaptive trigger effect through `SDL_GameControllerSendEffect` to the controller in use, only when the level or controller changes, and none at exit or to a controller put down. The weapon effect (0x25) sets the two endpoint bits in its zone mask and releases after the end zone.
- Only R2 on the controller whose effect was successfully sent is scaled before its pressure is merged with other controller input. The report and the input threshold are defined in `platform/gx/include/sms_gx/fludd_trigger.h`.

A crash leaves the trigger as it was until the controller is turned off or plugged in again.
