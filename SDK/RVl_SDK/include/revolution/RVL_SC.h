#ifndef RVL_SC_H
#define RVL_SC_H

// Revolution SDK SC (system configuration): console language and screen aspect ratio (1 = 16:9).
extern "C" {
unsigned char SCGetLanguage(void);
unsigned char SCGetAspectRatio(void);
}

extern "C" unsigned char SCGetProgressiveMode(void);

#endif
