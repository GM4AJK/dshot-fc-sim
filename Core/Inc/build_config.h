/*
 * build_config.h — Select the role for this build.
 *
 * Uncomment exactly ONE of the two lines below, then rebuild.
 * In STM32CubeIDE you can alternatively set BOARD_FC or BOARD_ESC
 * as a preprocessor symbol under Project → Properties → C/C++ Build →
 * Settings → Preprocessor, which avoids editing this file.
 */

#ifndef BUILD_CONFIG_H
#define BUILD_CONFIG_H

#define BOARD_ESC
/* #define BOARD_ESC */

#if defined(BOARD_FC) && defined(BOARD_ESC)
#error "Define only one of BOARD_FC or BOARD_ESC"
#endif
#if !defined(BOARD_FC) && !defined(BOARD_ESC)
#error "Define either BOARD_FC or BOARD_ESC in build_config.h"
#endif

#endif /* BUILD_CONFIG_H */
