#include "e1400patch/patch_api.h"

E1400_PATCH_EXPORT int __cdecl e1400_patch_apply(const E1400PatchApi *api, E1400Target target)
{
    E1400MemoryEdit edit = {0};
    const uint8_t phase_threshold = 1;

    if (!api || target != E1400_TARGET_GAME || api->api_version < 3 ||
        api->struct_size < offsetof(E1400PatchApi, edit_memory) + sizeof(api->edit_memory) ||
        !api->edit_memory)
        return E1400_ERROR_ARGUMENT;

    /* Allow the stock lighting update on every change of the integer phase. */
    edit.struct_size = sizeof(edit);
    edit.target = target;
    edit.symbol = "shadow_phase_threshold";
    edit.offset = 2;
    edit.length = sizeof(phase_threshold);
    edit.expected_hash = 0x0f0c6cddu;
    edit.replacement = &phase_threshold;
    return api->edit_memory(api, &edit);
}
