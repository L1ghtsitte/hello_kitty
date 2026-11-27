/**
 * Built-in high-detail avatar profiles rendered into PSRAM once at
 * startup: Chrome Kitty and Cyber Skull (with a movable lower jaw).
 * RGB565 sprites use 0x0000 as color-key transparency; the compositor
 * blits them onto the black game canvas and draws the dynamic face on
 * top, so the avatars look detailed out of the box with no SD card.
 */
#pragma once
#include "gfx.h"

namespace avatar_builtin {

enum BuiltinId : uint8_t { BUILTIN_KITTY = 0, BUILTIN_SKULL };

struct Layer {
    uint16_t* pix;
    int w, h;
};

bool init();                      /* render sprites into PSRAM (idempotent) */
void shutdown();
bool ready();
const Layer* kittyBase();
const Layer* skullBase();
const Layer* skullJaw();

/* color-key blit: 0x0000 pixels are skipped */
void blitKey(gfx::Gfx& g, const Layer& l, int dx, int dy);

}  // namespace avatar_builtin
