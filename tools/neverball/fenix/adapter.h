#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void nb_fenix_present(void);
void nb_fenix_reset(void);
const uint16_t* nb_fenix_pixels(void);
unsigned nb_fenix_frames(void);
unsigned nb_fenix_triangles(void);
#ifdef __cplusplus
}
#endif
