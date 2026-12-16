/* REPLIKANT's parameters: P(enum, id, name, min, max, default, kind)
 * kind: C continuous, S switch (0/1), K a choice (0..max, names from choiceNames()). Values are in the units the engine uses.
 * The ids never change after a release. */
/* the pedal's face, as on the original: two analog lines, left and right */
P(TIMEL,    "time_l",    "Time L",      80.0f, 1200.0f, 420.0f, C)   /* ms: the quarter note of the left line */
P(TIMER,    "time_r",    "Time R",      80.0f, 1200.0f, 420.0f, C)   /* ms: the right line's */
P(EDIT,     "time_edit", "Mod // Time",  0.0f, 2.0f, 0.0f,  K)        /* which line TIME (and the taps) set: SYNC, L, R */
P(FBL,      "fb_l",      "Feedback L",   0.0f, 1.0f, 0.42f, C)
P(FBR,      "fb_r",      "Feedback R",   0.0f, 1.0f, 0.42f, C)
P(MIX,      "mix",       "Mix",          0.0f, 1.0f, 0.35f, C)        /* noon: both full; 1: only the repeats (a send) */
P(MOD,      "mod",       "Mod",          0.0f, 1.0f, 0.2f,  C)        /* how deep the left line wobbles (with SYNC: both) */
P(TONE,     "tone",      "Tone",         0.0f, 1.0f, 0.5f,  C)        /* a tilt on the repeats: dark .. bright, flat at noon */
P(DIVL,     "div_l",     "Div L",        0.0f, 2.0f, 0.0f,  K)        /* quarter, dotted eighth, eighth */
P(DIVR,     "div_r",     "Div R",        0.0f, 2.0f, 1.0f,  K)
P(PATH,     "path",      "Feedback Path", 0.0f, 2.0f, 0.0f, K)        /* PARALLEL, PING-PONG, SERIES */
P(RATE,     "rate",      "Rate",         0.0f, 1.0f, 0.3f,  C)        /* the wobble's speed: 0.05 .. 8 Hz */
P(WAVE,     "wave",      "Wave",         0.0f, 2.0f, 0.0f,  K)        /* SINE, SQUARE, RANDOM */
P(PHASE,    "phase",     "Phase",        0.0f, 2.0f, 1.0f,  K)        /* between the lines: 0, 90, 180 degrees */
/* the replicant's own */
P(SMOG,     "smog",      "Smog",         0.0f, 1.0f, 0.2f,  C)        /* the repeats smeared into a cloud */
P(LIFESPAN, "lifespan",  "Lifespan",     0.0f, 1.0f, 0.3f,  C)        /* every repeat ages: darker, thinner, wobblier */
P(DUCK,     "duck",      "Duck",         0.0f, 1.0f, 0.0f,  C)        /* the repeats step aside while you play */
P(SYNC,     "sync",      "Host Sync",    0.0f, 1.0f, 0.0f,  S)        /* TIME follows the host's tempo in note values */
P(TRAILS,   "trails",    "Trails",       0.0f, 1.0f, 1.0f,  S)        /* off: the repeats ring out when bypassed */
/* the footswitches */
P(ON,       "on",        "On",           0.0f, 1.0f, 1.0f,  S)
P(FREEZE,   "freeze",    "Freeze",       0.0f, 1.0f, 0.0f,  S)        /* holds the loop as it is, forever */
P(OSC,      "osc",       "Oscillate",    0.0f, 1.0f, 0.0f,  S)        /* held: the feedback runs away */
/* the right line's own modulation (as on the original: with MOD // TIME at L or R, the lines are set apart) */
P(MODR,     "mod_r",     "Mod R",        0.0f, 1.0f, 0.2f,  C)
P(RATER,    "rate_r",    "Rate R",       0.0f, 1.0f, 0.3f,  C)
P(WAVER,    "wave_r",    "Wave R",       0.0f, 2.0f, 0.0f,  K)
/* the replicant's rain: the repeats break into drops that fall across the stereo field ("like tears in rain") */
P(RAIN,     "rain",      "Rain",         0.0f, 1.0f, 0.0f,  C)
