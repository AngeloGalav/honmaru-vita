/* A plugin of qemu-user's: how often each run of instructions is done, for tools/arm_cost.sh. Built against qemu's own header. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

struct Run { uint64_t pc, count; unsigned n; struct Run* next; };
static struct Run* table[1 << 16];
static FILE* to;

static void made(qemu_plugin_id_t id, struct qemu_plugin_tb* tb) {
    const uint64_t pc = qemu_plugin_tb_vaddr(tb);
    const unsigned n = (unsigned)qemu_plugin_tb_n_insns(tb);
    struct Run** at = &table[(pc >> 1) & 0xFFFF];
    while (*at && ((*at)->pc != pc || (*at)->n != n))
        at = &(*at)->next;
    if (!*at) {
        *at = calloc(1, sizeof **at);
        (*at)->pc = pc, (*at)->n = n;
    }
    qemu_plugin_register_vcpu_tb_exec_inline(tb, QEMU_PLUGIN_INLINE_ADD_U64, &(*at)->count, 1);
}
static void over(qemu_plugin_id_t id, void* p) {
    for (unsigned k = 0; k < 1 << 16; k++)
        for (struct Run* r = table[k]; r; r = r->next)
            fprintf(to, "%" PRIx64 " %u %" PRIu64 "\n", r->pc, r->n, r->count);
    fclose(to);
}
QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id, const qemu_info_t* info, int argc, char** argv) {
    to = fopen(argc ? argv[0] + 4 : "count.txt", "w"); /* out=<file> */
    if (!to)
        return 1;
    qemu_plugin_register_vcpu_tb_trans_cb(id, made);
    qemu_plugin_register_atexit_cb(id, over, 0);
    return 0;
}
