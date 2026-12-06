#include "../patches/equipfix/equipfix.c"

static EquipmentRow test_rows[EQUIPMENT_ROWS];
static uint32_t test_roster[EQUIPMENT_ROWS];
static uint8_t rows_operand[5], roster_operand[5];
static int32_t freed[24];
static int32_t destroyed[3];
static size_t freed_count, destroyed_count;
static int refresh_calls;
static int invalid_arguments;
typedef int (__cdecl *Refresh)(int32_t, int32_t);
static Refresh detour;

static void __cdecl fake_free_control(int32_t id)
{
    if (freed_count < sizeof(freed) / sizeof(freed[0]))
        freed[freed_count] = id;
    ++freed_count;
}

static int __cdecl fake_destroy_window(int32_t id)
{
    if (destroyed_count < sizeof(destroyed) / sizeof(destroyed[0]))
        destroyed[destroyed_count] = id;
    ++destroyed_count;
    return 1;
}

static int __cdecl fake_original_refresh(int32_t form, int32_t window)
{
    ++refresh_calls;
    if (form != 40 || window != 41)
        invalid_arguments = 1;

    /* Model native insertion into the first free row. A zero employee with
     * cached controls is invalid even if the portrait has disappeared. */
    for (size_t i = 0; i < EQUIPMENT_ROWS && test_roster[i]; ++i) {
        size_t first_free = EQUIPMENT_ROWS;
        size_t row;
        for (row = 0; row < EQUIPMENT_ROWS; ++row) {
            if (test_rows[row].employee == test_roster[i])
                break;
            if (first_free == EQUIPMENT_ROWS && !test_rows[row].employee)
                first_free = row;
        }
        if (row == EQUIPMENT_ROWS && first_free < EQUIPMENT_ROWS) {
            EquipmentRow *empty = &test_rows[first_free];
            if (empty->portrait != -1 || empty->background != -1 || empty->window != -1)
                invalid_arguments = 1;
            for (size_t slot = 0; slot < EQUIPMENT_SLOTS; ++slot) {
                if (empty->weapons[slot].control != -1 || empty->weapons[slot].item)
                    invalid_arguments = 1;
            }
            empty->employee = test_roster[i];
        }
    }
    return 42;
}

static void *fake_symbol(const E1400PatchApi *api, E1400Target target, const char *name)
{
    (void)api;
    if (target != E1400_TARGET_GAME)
        return NULL;
    if (strcmp(name, "equipment_rows_operand") == 0)
        return rows_operand;
    if (strcmp(name, "equipment_roster_operand") == 0)
        return roster_operand;
    if (strcmp(name, "ui_control_free") == 0)
        return fake_free_control;
    if (strcmp(name, "ui_window_destroy") == 0)
        return fake_destroy_window;
    return NULL;
}

static int capture_hook(const E1400PatchApi *api, E1400Target target, const char *symbol, void *replacement,
                        void **original)
{
    (void)api;
    if (target != E1400_TARGET_GAME || strcmp(symbol, "equipment_refresh") != 0)
        return E1400_ERROR_ARGUMENT;
    detour = (Refresh)replacement;
    *original = fake_original_refresh;
    return E1400_OK;
}

int main(void)
{
    E1400PatchApi api = {0};
    uint32_t background_address = (uint32_t)(uintptr_t)&test_rows[0].background;
    uint32_t roster_address = (uint32_t)(uintptr_t)test_roster;
    EquipmentRow untouched;

    for (size_t i = 0; i < EQUIPMENT_ROWS; ++i) {
        test_rows[i].portrait = -1;
        test_rows[i].background = -1;
        test_rows[i].window = -1;
        for (size_t slot = 0; slot < EQUIPMENT_SLOTS; ++slot)
            test_rows[i].weapons[slot].control = -1;
    }
    for (size_t i = 0; i < 4; ++i) {
        test_rows[i].employee = test_roster[i] = (uint32_t)(100 + i);
        test_rows[i].portrait = (int32_t)(10 + i);
        test_rows[i].background = (int32_t)(20 + i);
        test_rows[i].window = (int32_t)(30 + i);
        test_rows[i].weapons[0] = (EquipmentSlot){.control = (int32_t)(50 + i), .item = 20};
        test_rows[i].weapons[5] = (EquipmentSlot){.control = (int32_t)(60 + i), .item = 21};
    }
    untouched = test_rows[0];

    memcpy(rows_operand + 1, &background_address, sizeof(background_address));
    memcpy(roster_operand + 1, &roster_address, sizeof(roster_address));
    api.api_version = E1400_PATCH_API_VERSION;
    api.struct_size = sizeof(api);
    api.patch_symbol = fake_symbol;
    api.hook = capture_hook;
    if (e1400_patch_apply(&api, E1400_TARGET_GAME) != E1400_OK || !detour)
        return 1;
    if (detour(40, 41) != 42 || freed_count || destroyed_count)
        return 2;

    /* Two departed employees surround the survivor that must move up. */
    test_roster[1] = test_roster[2];
    test_roster[2] = test_roster[3] = 0;
    if (detour(40, 41) != 42 || invalid_arguments || refresh_calls != 2)
        return 3;
    if (memcmp(&test_rows[0], &untouched, sizeof(untouched)) || test_rows[1].employee != 102 ||
        test_rows[2].employee || test_rows[3].employee)
        return 4;
    if (freed_count != 12 || destroyed_count != 3)
        return 5;
    for (int32_t i = 1; i < 4; ++i) {
        const int32_t *ids = &freed[4 * (i - 1)];
        if (ids[0] != 50 + i || ids[1] != 60 + i || ids[2] != 10 + i || ids[3] != 20 + i ||
            destroyed[i - 1] != 30 + i)
            return 6;
    }

    test_roster[2] = 101;
    if (detour(40, 41) != 42 || invalid_arguments || test_rows[2].employee != 101 || freed_count != 12 ||
        destroyed_count != 3)
        return 7;
    return 0;
}
