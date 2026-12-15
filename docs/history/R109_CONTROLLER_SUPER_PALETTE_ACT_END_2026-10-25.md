# r109: controller menus, Super palette on every frame, Super ends at the act-end score card

1. Controller (SDL3 gamepad API = XInput pads on Windows). Gameplay already read D-pad, left stick (dead zone 12000),
   A = jump/transform (NGPC A), B = NGPC B, Start = Option. Added: Xbox X/Y mirror A/B; LB toggles Options (F1),
   RB toggles Cheats (F2); in an open menu D-pad up/down moves a ">" cursor, A toggles the item, B or Back closes.
2. Super palette on all frames: Sonic frames that are not replaced by Super art (standing, walking, ball, spring,
   hurt...) are now drawn with the Super palette lines, so they are gold and flash with the cycle. Pen layouts traced
   to match (Sonic body 0fff/0f55/0000 vs Super 0fff/00df/0000). Verified headless: ball/spring frames gold/white.
   SUPERNORECOLOR=1 = old behaviour.
3. Act end: hook at 0x3DB153 (act-end sequence; first runs as Sonic passes the signpost, before the score card).
   In every level except Chaotic Space (13, 14) Super is ended there and cannot be restarted until the next
   InitLevel. Verified NSI1: Super at 3880, ended 3892, score card 4120+ shows normal Sonic, no re-transform
   (before the block, the route's A press re-transformed at 3950 on the card). SUPERKEEPATACTEND=1 = old behaviour.

Headless only, ctest 16/16. Frontend not compiled here (no SDL3): syntax-checked against a stub SDL3 header.
