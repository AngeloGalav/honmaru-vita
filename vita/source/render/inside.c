#include "shared.h" // vitaGL's own

#include "inside.h"

SceGxmContext* inside_context(void) { return gxm_context; }
SceGxmShaderPatcher* inside_patcher(void) { return gxm_shader_patcher; }
SceGxmMultisampleMode inside_samples(void) { return msaa_mode; }
int inside_waits(void) { return in_use_framebuffer != active_write_fb || dirty_framebuffer || dirty_query || dirty_scissor_state; }
void inside_ready(void) { scene_reset(); }
void* inside_vertex_numbers(uint32_t bytes) { return vglReserveVertexUniformBuffer(bytes); }
void* inside_fragment_numbers(uint32_t bytes) { return vglReserveFragmentUniformBuffer(bytes); }
const SceGxmTexture* inside_texture(unsigned id) {
    texture_slots[id].last_frame = vgl_framecount; // or it may be freed while the chip draws with it
    return &texture_slots[id].gxm_tex;
}
const uint16_t* inside_order(void) { return default_idx_ptr; }
void inside_tiles(int x, int y, int w, int h) {
    const int high = in_use_framebuffer ? in_use_framebuffer->height : DISPLAY_HEIGHT;
    const int top = high - y - h; // its targets are the other way up
    sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, x, top < 0 ? 0 : top, x + w - 1, high - y - 1);
}
void inside_all_tiles(void) {
    const int wide = in_use_framebuffer ? in_use_framebuffer->width : DISPLAY_WIDTH, high = in_use_framebuffer ? in_use_framebuffer->height : DISPLAY_HEIGHT;
    sceGxmSetRegionClip(gxm_context, SCE_GXM_REGION_CLIP_OUTSIDE, 0, 0, wide - 1, high - 1);
}
void inside_done(void) { dirty_shader_vert_unifs = dirty_shader_frag_unifs = GL_TRUE; }
