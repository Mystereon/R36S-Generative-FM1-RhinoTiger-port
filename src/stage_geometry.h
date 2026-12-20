/* stage_geometry.h - the CLUB STAGE set from the club-stage clip
 * supplied by the project owner 2026-12-09 (see
 * rotoscope/DUET-SOURCE.md: origin unstated, personal-preview
 * family only, never for public release).
 *
 * The set (platform, DJ booth, stairs, railings) never moves in
 * the source, so it was extracted as the >95%-presence mass of
 * the whole clip and traced as ONE closed outline polyline -
 * static scenery the scene-life work can draw as line art under
 * the living cast (podium_l_frames.h, dj_frames.h,
 * podium_r_frames.h).
 *
 * Box: 256x144 (the 1280x720 source at 1/5 scale). Points are
 * (y, x) uint8 pairs, clockwise from the top-left of the mass.
 * The polyline is the OUTER silhouette of the set: the stairs'
 * steps and the railing posts are its boundary; the booth's
 * deck plinths are the two bumps on the top edge at centre.
 *
 * Staging constants (stage-box px): the deck surface the podium
 * dancers stand on is y=85 (source 425); the booth top line -
 * the DJ figure's baseline - is y=82 (source 412); podium
 * centres x=94 (L) and x=185 (R); booth centre x=142 (source
 * 300-590 / 590-830 / 830-1060 bands at 1/5 scale: podium-L
 * figure band 60..118, DJ band 118..166, podium-R band
 * 166..212). */
#define STG_BOX_W 256
#define STG_BOX_H 144
#define STG_POINTS 111
#define STG_DECK_Y 85
#define STG_BOOTH_Y 82
static const uint8_t stg_outline[STG_POINTS][2] = {
    {79,6}, {80,7}, {91,6}, {92,6}, {93,6}, {115,6},
    {122,3}, {124,3}, {124,6}, {130,5}, {131,2}, {132,2},
    {132,7}, {131,11}, {130,10}, {130,7}, {124,7}, {124,17},
    {125,18}, {125,53}, {130,53}, {131,49}, {132,50}, {132,55},
    {131,58}, {130,166}, {130,201}, {131,202}, {131,208}, {130,209},
    {130,208}, {129,205}, {125,205}, {125,235}, {123,235}, {123,249},
    {129,250}, {129,246}, {130,246}, {131,248}, {130,255}, {130,254},
    {129,251}, {123,251}, {123,253}, {121,254}, {114,250}, {93,250},
    {92,251}, {90,250}, {80,250}, {79,250}, {50,233}, {51,233},
    {52,234}, {61,234}, {62,233}, {64,234}, {91,234}, {91,205},
    {90,205}, {80,204}, {79,205}, {50,193}, {52,194}, {61,194},
    {62,193}, {64,194}, {85,194}, {85,156}, {83,156}, {83,140},
    {85,140}, {85,137}, {81,136}, {81,135}, {81,134}, {81,133},
    {81,132}, {81,131}, {81,130}, {81,129}, {81,128}, {81,127},
    {81,126}, {81,124}, {81,123}, {85,123}, {85,119}, {83,119},
    {83,104}, {85,104}, {85,62}, {64,62}, {62,62}, {61,62},
    {51,62}, {50,62}, {49,62}, {49,61}, {79,53}, {80,54},
    {91,53}, {91,20}, {63,20}, {61,21}, {60,20}, {51,20},
    {50,21}, {49,21}, {51,19},
};
