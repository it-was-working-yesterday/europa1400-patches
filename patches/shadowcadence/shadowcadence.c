#include "e1400patch/patch_api.h"

#include <string.h>
#include <windows.h>

typedef void (__cdecl *ClockRefresh)(const void *clock);
typedef uint8_t (__cdecl *ApplyLightSet)(unsigned set, float fraction, float scale, unsigned full_refresh);
typedef uint8_t (__cdecl *BlendLight)(void *light, unsigned set, float fraction);
typedef uint8_t (__cdecl *SceneVisitor)(void *object, void *context);
typedef uint8_t (__cdecl *WalkScene)(void *root, void *object, unsigned mask, SceneVisitor visitor, void *context);
typedef void (__cdecl *RenderScene)(uint32_t arg1, uint32_t arg2);

static ClockRefresh original_clock_refresh;
static ApplyLightSet original_apply_light_set;
static RenderScene original_render_scene;
static BlendLight blend_light;
static WalkScene walk_scene;
static void *const *scene_root;
static const unsigned *scene_slot;
static unsigned clock_refresh_depth;
static int rendering;

static struct {
    void *root;
    unsigned slot;
    uint32_t sample_time;
    uint32_t duration;
    float start;
    float target;
} transition;

static float displayed_phase(uint32_t now)
{
    const uint32_t elapsed = now - transition.sample_time;
    if (elapsed >= transition.duration)
        return transition.target;
    return transition.start + (transition.target - transition.start) *
        ((float)elapsed / (float)transition.duration);
}

static void __cdecl clock_refresh(const void *clock)
{
    ++clock_refresh_depth;
    original_clock_refresh(clock);
    --clock_refresh_depth;
}

static uint8_t __cdecl apply_light_set(unsigned set, float fraction, float scale, unsigned full_refresh)
{
    const uint8_t result = original_apply_light_set(set, fraction, scale, full_refresh);
    if (!result)
        return result;

    if (!clock_refresh_depth || scale != 1.0f || !*scene_root) {
        transition.root = NULL;
        return result;
    }

    const float phase = (float)set + fraction;
    const uint32_t now = GetTickCount();
    const uint32_t interval = now - transition.sample_time;
    const int same_scene = transition.root == *scene_root && transition.slot == *scene_slot;
    const float delta = phase - transition.target;
    if (same_scene && delta == 0.0f)
        return result;

    /* Use the preceding sample interval for a causal blend. Snap on scene or
     * clock jumps and after long gaps instead of replaying old lighting. */
    const int adjacent = same_scene && delta > 0.0f && delta <= 0.031f && interval <= 15000;
    transition.start = adjacent ? displayed_phase(now) : phase;
    transition.target = phase;
    transition.sample_time = now;
    transition.duration = adjacent ? interval : 0;
    transition.root = *scene_root;
    transition.slot = *scene_slot;
    return result;
}

static uint8_t __cdecl blend_projector(void *light, void *context)
{
    const float phase = *(const float *)context;
    const unsigned set = (unsigned)phase;
    blend_light(light, set, phase - (float)set);
    return 1;
}

static void __cdecl render_scene(uint32_t arg1, uint32_t arg2)
{
    void *const root = *scene_root;
    const unsigned slot = *scene_slot;
    if (transition.root != root || transition.slot != slot)
        transition.root = NULL;

    float phase = displayed_phase(GetTickCount());
    if (rendering || !transition.root || phase == transition.target) {
        original_render_scene(arg1, arg2);
        return;
    }

    /* Only type-8 shadow projectors see the interpolated phase. Restore the
     * simulation's authored state once the render pass is finished. */
    float target = transition.target;
    rendering = 1;
    walk_scene(root, NULL, 0x10, blend_projector, &phase);
    original_render_scene(arg1, arg2);
    if (root == *scene_root && slot == *scene_slot && transition.root == root && target == transition.target)
        walk_scene(root, NULL, 0x10, blend_projector, &target);
    rendering = 0;
}

static int edit_operand(const E1400PatchApi *api, E1400Target target, const char *symbol,
    uint32_t offset, uint32_t hash, const void *replacement, uint32_t length)
{
    E1400MemoryEdit edit = {0};
    edit.struct_size = sizeof(edit);
    edit.target = target;
    edit.symbol = symbol;
    edit.offset = offset;
    edit.length = length;
    edit.expected_hash = hash;
    edit.replacement = replacement;
    return api->edit_memory(api, &edit);
}

E1400_PATCH_EXPORT int __cdecl e1400_patch_apply(const E1400PatchApi *api, E1400Target target)
{
    const uint8_t phase_threshold = 1;
    const float direction_tolerance = 0.001f;
    const float position_tolerance = 0.1f;

    if (!api || target != E1400_TARGET_GAME || api->api_version < 3 ||
        api->struct_size < offsetof(E1400PatchApi, patch_symbol) + sizeof(api->patch_symbol) ||
        !api->patch_symbol || !api->edit_memory || !api->hook)
        return E1400_ERROR_ARGUMENT;

    const uint8_t *root_load = api->patch_symbol(api, target, "shadow_scene_root_operand");
    const uint8_t *slot_load = api->patch_symbol(api, target, "shadow_scene_slot_operand");
    walk_scene = (WalkScene)api->patch_symbol(api, target, "scene_walk_with_context");
    blend_light = (BlendLight)api->patch_symbol(api, target, "light_blend_keyframes");
    if (!root_load || !slot_load || !walk_scene || !blend_light)
        return E1400_ERROR_ARGUMENT;

    /* Read the live addresses from the verified instructions after PE relocation. */
    memcpy(&scene_root, root_load + 2, sizeof(scene_root));
    memcpy(&scene_slot, slot_load + 2, sizeof(scene_slot));

    int result = api->hook(api, target, "time_of_day_refresh", clock_refresh, (void **)&original_clock_refresh);
    if (!result)
        result = api->hook(api, target, "light_set_apply", apply_light_set, (void **)&original_apply_light_set);
    if (!result)
        result = api->hook(api, target, "render_projected_shadows", render_scene, (void **)&original_render_scene);
    if (!result)
        result = edit_operand(api, target, "shadow_phase_threshold", 2, 0x0f0c6cddu,
            &phase_threshold, sizeof(phase_threshold));
    if (!result)
        result = edit_operand(api, target, "shadow_direction_tolerance", 4, 0xa2d8ca81u,
            &direction_tolerance, sizeof(direction_tolerance));
    if (!result)
        result = edit_operand(api, target, "shadow_position_tolerance", 4, 0x1b587698u,
            &position_tolerance, sizeof(position_tolerance));
    return result;
}
