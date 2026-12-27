#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/// Whether a gate pulse got stuck since the last call. Pulses are sent again afterwards.
bool panel_rmt_reset_stuck(void);

#ifdef __cplusplus
}
#endif
