#include "core/engine.h"

// Thunks for engine functions with register arguments.
extern "C" __attribute__((naked)) void qol_Sys_QueEvent(int /*time*/, int /*type*/, int /*value*/, int /*value2*/) {
    __asm__ volatile(
        "mov 4(%esp), %eax\n\t"      // time -> EAX
        "push $0\n\t"                // ptr
        "push $0\n\t"                // ptrLength
        "push 0x18(%esp)\n\t"        // value2 (was at 16, +8 pushed)
        "push 0x18(%esp)\n\t"        // value  (was at 12, +12 pushed)
        "push 0x18(%esp)\n\t"        // type   (was at 8,  +16 pushed)
        "mov $0x4500D0, %ecx\n\t"
        "call *%ecx\n\t"
        "add $20, %esp\n\t"
        "ret\n\t");
}

// G_SightTrace: usercall EBX = end, ESI = mins, EDI = maxs; stack (int* hit, start, passEnt, passEnt2, mask)
extern "C" __attribute__((naked)) void qol_G_SightTrace(int* /*hit*/, const float* /*start*/, const float* /*end*/,
                                                        int /*passEnt*/, int /*passEnt2*/, int /*mask*/) {
    __asm__ volatile(
        "push %ebx\n\t"
        "push %esi\n\t"
        "push %edi\n\t"
        "mov 0x18(%esp), %ebx\n\t"   // end
        "mov $0x56CE9C, %esi\n\t"    // mins = vec3_origin
        "mov %esi, %edi\n\t"         // maxs = vec3_origin
        "push 0x24(%esp)\n\t"        // mask
        "push 0x24(%esp)\n\t"        // passEnt2
        "push 0x24(%esp)\n\t"        // passEnt
        "push 0x20(%esp)\n\t"        // start
        "push 0x20(%esp)\n\t"        // hit
        "mov $0x44C3C0, %eax\n\t"
        "call *%eax\n\t"
        "add $20, %esp\n\t"
        "pop %edi\n\t"
        "pop %esi\n\t"
        "pop %ebx\n\t"
        "ret\n\t");
}

namespace qol::engine {
int SightTraceHit(const float* start, const float* end, int passEnt, int passEnt2, int mask) {
    int hit = 1;
    qol_G_SightTrace(&hit, start, end, passEnt, passEnt2, mask);
    return hit;
}
void Sys_QueEvent(int time, int type, int value, int value2) { qol_Sys_QueEvent(time, type, value, value2); }
} // namespace qol::engine
