/* OpenDIADS-RTE -- the in-process signal array backend (T7).
 *
 * The array itself is host-owned (contract 4: the image carries no signal table). These
 * helpers are the persona-side accessors: bounds-checked, no file-scope state (T-2).
 */
#include <stddef.h>

#include "opendiads_bc.h"

void odi_hal_signal_init(odi_signal *signal, odi_u32 count, odi_i32 fill)
{
    odi_u32 i;

    if (signal == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        signal[i] = fill;
    }
}

odi_i32 odi_hal_signal_get(const odi_signal *signal, odi_u32 count, odi_u32 idx)
{
    if (signal == NULL || idx >= count) {
        return 0;
    }
    return signal[idx];
}

odi_u8 odi_hal_signal_set(odi_signal *signal, odi_u32 count, odi_u32 idx, odi_i32 value)
{
    if (signal == NULL || idx >= count) {
        return ODI_BC_ERR_LOAD_ARG;
    }
    signal[idx] = value;
    return ODI_BC_OK;
}