/**
 * Embedded SVG icon sources (Liquid Chrome set). Generated from
 * assets/icons/*.svg - deployed to <fs>/themes/liquid_chrome/icons/
 * on first boot by icon_manager, rasterized into PSRAM + .bin cache.
 */
#pragma once

struct IconSvgEntry {
    const char* file;
    const char* svg;
};

static const char SVG_APP_ARCADE_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <ellipse cx="32" cy="24" rx="21" ry="15" fill="url(#chrome)" stroke="#606060" stroke-width="0.8"/>
  <path d="M 17 12 L 22 3 L 28 11 Z" fill="url(#steel)"/>
  <path d="M 47 12 L 42 3 L 36 11 Z" fill="url(#steel)"/>
  <ellipse cx="24" cy="22" rx="2.6" ry="3.4" fill="#1A1A1A"/>
  <ellipse cx="40" cy="22" rx="2.6" ry="3.4" fill="#1A1A1A"/>
  <ellipse cx="32" cy="27" rx="2.2" ry="1.6" fill="#808080"/>
  <path d="M 28 32 Q 32 35 36 32" fill="none" stroke="#1A1A1A" stroke-width="1.2"/>
  <path d="M 14 27 L 5 24 M 14 31 L 5 32 M 50 27 L 59 24 M 50 31 L 59 32" stroke="#2A2A2A" stroke-width="1"/>
  <path d="M 20 9 L 13 4 L 12 13 Z" fill="url(#glow)"/>
  <path d="M 24 10 L 30 5 L 31 14 Z" fill="url(#glow)"/>
  <circle cx="22" cy="9" r="2.6" fill="#E0E0E0" stroke="#606060" stroke-width="0.6"/>
  <ellipse cx="32" cy="42" rx="26" ry="10" fill="none" stroke="url(#ringfade)" stroke-width="2.4"/>
  <circle cx="56" cy="40" r="2.2" fill="#FFFFFF"/>
</svg>
)iconsvg";

static const char SVG_APP_FX_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <rect x="10" y="14" width="44" height="18" rx="4" fill="url(#steel)" stroke="#606060" stroke-width="0.8"/>
  <circle cx="19" cy="23" r="4.6" fill="#1A1A1A" stroke="#E0E0E0" stroke-width="1.4"/>
  <line x1="19" y1="23" x2="21.8" y2="20.2" stroke="#FFFFFF" stroke-width="1.4"/>
  <circle cx="30" cy="23" r="4.6" fill="#1A1A1A" stroke="#E0E0E0" stroke-width="1.4"/>
  <line x1="30" y1="23" x2="27.4" y2="20.4" stroke="#FFFFFF" stroke-width="1.4"/>
  <circle cx="44" cy="23" r="3" fill="#1A1A1A" stroke="#E0E0E0" stroke-width="1.2"/>
  <rect x="14" y="35" width="36" height="1.6" fill="#2A2A2A"/>
  <rect x="13" y="40" width="38" height="18" rx="4" fill="url(#tile)" stroke="url(#chrome)" stroke-width="1.8"/>
  <circle cx="32" cy="49" r="6.5" fill="#0D0D0D" stroke="#C0C0C0" stroke-width="1.6"/>
  <circle cx="32" cy="49" r="3" fill="url(#chrome)"/>
</svg>
)iconsvg";

static const char SVG_APP_KILLSWITCH_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <circle cx="32" cy="32" r="20" fill="none" stroke="url(#chrome)" stroke-width="3"/>
  <circle cx="32" cy="32" r="24.5" fill="none" stroke="#2A2A2A" stroke-width="1.2"/>
  <path d="M 35 14 L 24 34 L 31 34 L 28 50 L 41 28 L 33 28 Z" fill="url(#glow)" stroke="#E0E0E0" stroke-width="0.6"/>
  <path d="M 27 20 A 14 14 0 0 0 18 30" fill="none" stroke="#E0E0E0" stroke-width="1.4" opacity="0.7"/>
</svg>
)iconsvg";

static const char SVG_APP_LED_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <path d="M 32 10 L 44 26 L 40 46 L 24 46 L 20 26 Z" fill="url(#chrome)" stroke="#606060" stroke-width="0.8"/>
  <path d="M 32 10 L 32 46 M 20 26 L 44 26 M 22 36 L 42 36" stroke="#808080" stroke-width="0.9" opacity="0.85"/>
  <path d="M 32 14 L 36 26 L 32 42 L 28 26 Z" fill="#E0E0E0" opacity="0.75"/>
  <g stroke="#C0C0C0" stroke-width="1.6">
    <line x1="32" y1="6" x2="32" y2="2"/>
    <line x1="14" y1="16" x2="10" y2="12"/>
    <line x1="50" y1="16" x2="54" y2="12"/>
    <line x1="8" y1="32" x2="3" y2="32"/>
    <line x1="56" y1="32" x2="61" y2="32"/>
  </g>
</svg>
)iconsvg";

static const char SVG_APP_PLAYER_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <circle cx="32" cy="26" r="17" fill="url(#tile)" stroke="url(#chrome)" stroke-width="2"/>
  <circle cx="32" cy="26" r="11.5" fill="none" stroke="#2A2A2A" stroke-width="1.2"/>
  <circle cx="32" cy="26" r="7" fill="none" stroke="#2A2A2A" stroke-width="1"/>
  <circle cx="32" cy="26" r="2.6" fill="url(#chrome)"/>
  <path d="M 20 13 A 17 17 0 0 1 32 9" fill="none" stroke="#E0E0E0" stroke-width="2" opacity="0.8"/>
  <g stroke="url(#chrome)" stroke-width="3">
    <line x1="14" y1="58" x2="14" y2="50"/>
    <line x1="20" y1="58" x2="20" y2="44"/>
    <line x1="26" y1="58" x2="26" y2="54"/>
    <line x1="32" y1="58" x2="32" y2="42"/>
    <line x1="38" y1="58" x2="38" y2="50"/>
    <line x1="44" y1="58" x2="44" y2="46"/>
    <line x1="50" y1="58" x2="50" y2="54"/>
  </g>
  <rect x="12" y="60" width="40" height="1.5" fill="#2A2A2A"/>
</svg>
)iconsvg";

static const char SVG_APP_SETLIST_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <rect x="12" y="10" width="40" height="44" rx="6" fill="url(#tile)" stroke="url(#chrome)" stroke-width="1.8"/>
  <g stroke="url(#chrome)" stroke-width="2.4">
    <line x1="18" y1="20" x2="34" y2="20"/>
    <line x1="18" y1="30" x2="34" y2="30"/>
    <line x1="18" y1="40" x2="34" y2="40"/>
  </g>
  <circle cx="46" cy="20" r="3.2" fill="url(#glow)"/>
  <circle cx="46" cy="30" r="3.2" fill="#808080"/>
  <circle cx="46" cy="40" r="3.2" fill="#808080"/>
  <line x1="44" y1="46" x2="44" y2="50" stroke="#A0A0A0" stroke-width="1.4"/>
  <text x="49" y="53" font-family="sans-serif" font-size="9" fill="#C0C0C0" font-weight="bold">BPM</text>
</svg>
)iconsvg";

static const char SVG_APP_SETTINGS_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <g fill="url(#chrome)">
    <g transform="rotate(0 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
    <g transform="rotate(45 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
    <g transform="rotate(90 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
    <g transform="rotate(135 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
    <g transform="rotate(180 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
    <g transform="rotate(225 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
    <g transform="rotate(270 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
    <g transform="rotate(315 32 32)"><rect x="28" y="8" width="8" height="9" rx="2"/></g>
  </g>
  <circle cx="32" cy="32" r="17" fill="none" stroke="url(#chrome)" stroke-width="7"/>
  <circle cx="32" cy="32" r="17" fill="none" stroke="#606060" stroke-width="1"/>
  <circle cx="32" cy="32" r="7" fill="#1A1A1A" stroke="#E0E0E0" stroke-width="1.6"/>
  <circle cx="32" cy="32" r="3" fill="#C0C0C0"/>
</svg>
)iconsvg";

static const char SVG_APP_TUNER_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 64 64">
  <defs>
    <linearGradient id="tile" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#2A2A2A"/>
      <stop offset="1" stop-color="#1A1A1A"/>
    </linearGradient>
    <linearGradient id="chrome" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="0.55" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </linearGradient>
    <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#E0E0E0"/>
      <stop offset="1" stop-color="#808080"/>
    </linearGradient>
    <linearGradient id="ringfade" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0" stop-opacity="0"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.4" r="0.6">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#A0A0A0"/>
    </radialGradient>
  </defs>
  <rect x="0" y="0" width="64" height="64" rx="16" fill="url(#tile)"/>
  <rect x="1" y="1" width="62" height="62" rx="15" fill="none" stroke="#C0C0C0" stroke-width="1.4"/>
  <rect x="2" y="2" width="60" height="2" rx="1" fill="#E0E0E0" opacity="0.5"/>
  <circle cx="32" cy="30" r="19" fill="url(#tile)" stroke="url(#chrome)" stroke-width="2.2"/>
  <g stroke="#A0A0A0" stroke-width="1.3">
    <line x1="32" y1="13" x2="32" y2="18"/>
    <line x1="15" y1="30" x2="20" y2="30"/>
    <line x1="49" y1="30" x2="44" y2="30"/>
    <line x1="20" y1="17" x2="23.5" y2="20.5"/>
    <line x1="44" y1="17" x2="40.5" y2="20.5"/>
  </g>
  <line x1="32" y1="30" x2="44" y2="19" stroke="#FFFFFF" stroke-width="2.6"/>
  <circle cx="32" cy="30" r="3.4" fill="url(#chrome)"/>
  <path d="M 18 44 A 17 17 0 0 0 46 44" fill="none" stroke="#2A2A2A" stroke-width="2"/>
  <path d="M 18 44 A 17 17 0 0 0 46 44" fill="none" stroke="#E0E0E0" stroke-width="1" stroke-dasharray="2.5 2.5"/>
  <circle cx="32" cy="30" r="24" fill="none" stroke="#2A2A2A" stroke-width="1"/>
</svg>
)iconsvg";

static const char SVG_SYS_BATTERY_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <rect x="3" y="8" width="16" height="9" rx="2" fill="#1A1A1A" stroke="url(#s)" stroke-width="1.8"/>
  <rect x="20" y="10.5" width="2" height="4" rx="1" fill="#C0C0C0"/>
  <rect x="5" y="10" width="9" height="5" rx="1" fill="#E0E0E0"/>
</svg>
)iconsvg";

static const char SVG_SYS_BRIGHTNESS_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <circle cx="12" cy="12" r="4.6" fill="url(#s)"/>
  <g stroke="#E0E0E0" stroke-width="1.8" stroke-linecap="round">
    <line x1="12" y1="2.5" x2="12" y2="5"/>
    <line x1="12" y1="19" x2="12" y2="21.5"/>
    <line x1="2.5" y1="12" x2="5" y2="12"/>
    <line x1="19" y1="12" x2="21.5" y2="12"/>
    <line x1="5.3" y1="5.3" x2="7" y2="7"/>
    <line x1="17" y1="17" x2="18.7" y2="18.7"/>
    <line x1="5.3" y1="18.7" x2="7" y2="17"/>
    <line x1="17" y1="7" x2="18.7" y2="5.3"/>
  </g>
</svg>
)iconsvg";

static const char SVG_SYS_BT_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <path d="M 7 6 L 17 17 L 12 21.5 L 12 2.5 L 17 7 L 7 18" fill="none" stroke="url(#s)" stroke-width="2" stroke-linejoin="round" stroke-linecap="round"/>
</svg>
)iconsvg";

static const char SVG_SYS_CACHE_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <path d="M 4 6 L 20 6 L 17.5 19 A 2 2 0 0 1 15.5 20.5 L 8.5 20.5 A 2 2 0 0 1 6.5 19 Z" fill="#1A1A1A" stroke="url(#s)" stroke-width="1.8"/>
  <g stroke="#E0E0E0" stroke-width="1.6">
    <line x1="7" y1="9" x2="17" y2="9"/>
    <line x1="7.8" y1="13" x2="16.2" y2="13"/>
    <line x1="9" y1="17" x2="15" y2="17"/>
  </g>
</svg>
)iconsvg";

static const char SVG_SYS_ESPNOW_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <circle cx="12" cy="12" r="2.2" fill="#FFFFFF"/>
  <g fill="none" stroke="url(#s)" stroke-width="1.8" stroke-linecap="round">
    <path d="M 7.5 7.5 A 6.4 6.4 0 0 0 7.5 16.5"/>
    <path d="M 16.5 7.5 A 6.4 6.4 0 0 1 16.5 16.5"/>
    <path d="M 4.5 4.5 A 10.6 10.6 0 0 0 4.5 19.5" opacity="0.7"/>
    <path d="M 19.5 4.5 A 10.6 10.6 0 0 1 19.5 19.5" opacity="0.7"/>
  </g>
</svg>
)iconsvg";

static const char SVG_SYS_LED_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <path d="M 12 4 L 16.5 11 L 14.8 17 L 9.2 17 L 7.5 11 Z" fill="url(#s)"/>
  <path d="M 12 7 L 13.8 11 L 12 15 L 10.2 11 Z" fill="#1A1A1A" opacity="0.85"/>
  <g stroke="#C0C0C0" stroke-width="1.6" stroke-linecap="round">
    <line x1="12" y1="1.5" x2="12" y2="3"/>
    <line x1="3.5" y1="7" x2="5.5" y2="8"/>
    <line x1="20.5" y1="7" x2="18.5" y2="8"/>
  </g>
</svg>
)iconsvg";

static const char SVG_SYS_MIDI_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <rect x="2" y="7" width="20" height="11" rx="2" fill="none" stroke="url(#s)" stroke-width="1.8"/>
  <g fill="#E0E0E0">
    <rect x="4.5" y="9" width="2.6" height="5"/>
    <rect x="8.5" y="9" width="2.6" height="5"/>
    <rect x="12.5" y="9" width="2.6" height="5"/>
    <rect x="16.5" y="9" width="2.6" height="5"/>
  </g>
</svg>
)iconsvg";

static const char SVG_SYS_PAIR_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <path d="M 8.5 12 L 5.5 14.8 A 3.6 3.6 0 1 0 9.2 18.5 L 12 15.5" fill="none" stroke="url(#s)" stroke-width="2.2" stroke-linecap="round"/>
  <path d="M 15.5 9.2 L 18.5 12 A 3.6 3.6 0 1 1 14.8 15.5" fill="none" stroke="#C0C0C0" stroke-width="2.2" stroke-linecap="round"/>
  <line x1="9.5" y1="9.5" x2="14.5" y2="14.5" stroke="#E0E0E0" stroke-width="2.2" stroke-linecap="round"/>
</svg>
)iconsvg";

static const char SVG_SYS_RADIO_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <rect x="3" y="12" width="18" height="8" rx="2" fill="#1A1A1A" stroke="url(#s)" stroke-width="1.8"/>
  <circle cx="16.5" cy="16" r="2.2" fill="url(#s)"/>
  <line x1="5.5" y1="16" x2="12" y2="16" stroke="#E0E0E0" stroke-width="1.8"/>
  <path d="M 5 9 A 9.5 9.5 0 0 1 9 5" fill="none" stroke="#E0E0E0" stroke-width="1.8" stroke-linecap="round"/>
  <path d="M 8 10.5 A 4.5 4.5 0 0 1 10 8" fill="none" stroke="#C0C0C0" stroke-width="1.5" stroke-linecap="round" opacity="0.8"/>
</svg>
)iconsvg";

static const char SVG_SYS_REBOOT_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <path d="M 6.5 6 A 8 8 0 1 0 12 4" fill="none" stroke="url(#s)" stroke-width="2.2" stroke-linecap="round"/>
  <path d="M 6.5 2.5 L 6.5 7.5 L 11.5 7.5" fill="none" stroke="#E0E0E0" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
</svg>
)iconsvg";

static const char SVG_SYS_SCENE_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <rect x="5" y="10" width="14" height="10" rx="2" fill="#1A1A1A" stroke="url(#s)" stroke-width="1.8"/>
  <path d="M 8.5 10 L 8.5 7 A 3.5 3.5 0 0 1 15.5 7 L 15.5 10" fill="none" stroke="url(#s)" stroke-width="1.8"/>
  <circle cx="12" cy="15" r="1.6" fill="#E0E0E0"/>
</svg>
)iconsvg";

static const char SVG_SYS_SD_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <path d="M 7 3 L 15 3 L 18 6 L 18 21 L 6 21 L 6 6 Z" fill="#2A2A2A" stroke="url(#s)" stroke-width="1.8"/>
  <g fill="#E0E0E0">
    <rect x="9" y="4.5" width="1.4" height="3"/>
    <rect x="11.4" y="4.5" width="1.4" height="3"/>
    <rect x="13.8" y="4.5" width="1.4" height="3"/>
  </g>
</svg>
)iconsvg";

static const char SVG_SYS_VOLUME_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <path d="M 4 9 L 8 9 L 13 4.5 L 13 19.5 L 8 15 L 4 15 Z" fill="url(#s)"/>
  <path d="M 16 8.5 A 5 5 0 0 1 16 15.5" fill="none" stroke="#E0E0E0" stroke-width="1.8" stroke-linecap="round"/>
  <path d="M 18.5 6 A 8.5 8.5 0 0 1 18.5 18" fill="none" stroke="#C0C0C0" stroke-width="1.6" stroke-linecap="round" opacity="0.7"/>
</svg>
)iconsvg";

static const char SVG_SYS_WIFI_SVG[] = R"iconsvg(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
  <defs>
    <linearGradient id="s" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#FFFFFF"/>
      <stop offset="1" stop-color="#C0C0C0"/>
    </linearGradient>
  </defs>
  <g fill="none" stroke="url(#s)" stroke-linecap="round">
    <path d="M 3 9 A 14 14 0 0 1 21 9" stroke-width="2.2"/>
    <path d="M 6.5 12.5 A 9.5 9.5 0 0 1 17.5 12.5" stroke-width="2"/>
    <path d="M 9.5 15.8 A 5 5 0 0 1 14.5 15.8" stroke-width="1.8"/>
  </g>
  <circle cx="12" cy="19.5" r="1.8" fill="#E0E0E0"/>
</svg>
)iconsvg";


static const IconSvgEntry ICON_SVG_TABLE[] = {
    { "app_arcade.svg", SVG_APP_ARCADE_SVG },
    { "app_fx.svg", SVG_APP_FX_SVG },
    { "app_killswitch.svg", SVG_APP_KILLSWITCH_SVG },
    { "app_led.svg", SVG_APP_LED_SVG },
    { "app_player.svg", SVG_APP_PLAYER_SVG },
    { "app_setlist.svg", SVG_APP_SETLIST_SVG },
    { "app_settings.svg", SVG_APP_SETTINGS_SVG },
    { "app_tuner.svg", SVG_APP_TUNER_SVG },
    { "sys_battery.svg", SVG_SYS_BATTERY_SVG },
    { "sys_brightness.svg", SVG_SYS_BRIGHTNESS_SVG },
    { "sys_bt.svg", SVG_SYS_BT_SVG },
    { "sys_cache.svg", SVG_SYS_CACHE_SVG },
    { "sys_espnow.svg", SVG_SYS_ESPNOW_SVG },
    { "sys_led.svg", SVG_SYS_LED_SVG },
    { "sys_midi.svg", SVG_SYS_MIDI_SVG },
    { "sys_pair.svg", SVG_SYS_PAIR_SVG },
    { "sys_radio.svg", SVG_SYS_RADIO_SVG },
    { "sys_reboot.svg", SVG_SYS_REBOOT_SVG },
    { "sys_scene.svg", SVG_SYS_SCENE_SVG },
    { "sys_sd.svg", SVG_SYS_SD_SVG },
    { "sys_volume.svg", SVG_SYS_VOLUME_SVG },
    { "sys_wifi.svg", SVG_SYS_WIFI_SVG },
};

#define ICON_SVG_COUNT (sizeof(ICON_SVG_TABLE) / sizeof(ICON_SVG_TABLE[0]))
