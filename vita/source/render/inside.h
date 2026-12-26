#pragma once
// What the drawing by libGXM itself (quick.cpp) needs of vitaGL's inside: vitaGL keeps the targets, the textures and the state that seldom changes.
#include <psp2/gxm.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
SceGxmContext* inside_context(void);
SceGxmShaderPatcher* inside_patcher(void);
SceGxmMultisampleMode inside_samples(void);
int inside_waits(void);  // it has something to do before the next draw: another target, or a scissor
void inside_ready(void); // does it: the scene is begun. What the chip was told of programs and numbers is lost then
void* inside_vertex_numbers(uint32_t bytes); // room for a program's numbers, and the chip told of it
void* inside_fragment_numbers(uint32_t bytes);
const SceGxmTexture* inside_texture(unsigned id); // to be drawn with in this frame
const uint16_t* inside_order(void); // 0, 1, 2 and so on
void inside_tiles(int x, int y, int w, int h); // only the chip's tiles that these pixels are in; from the target's first row, as OpenGL counts
void inside_all_tiles(void);
void inside_done(void); // vitaGL draws next: it tells the chip its numbers again
#ifdef __cplusplus
}
#endif
