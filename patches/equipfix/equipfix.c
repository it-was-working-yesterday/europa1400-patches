#include <string.h>

#include "e1400patch/patch_api.h"

enum { EQUIPMENT_ROWS = 32, EQUIPMENT_SLOTS = 6 };

typedef struct {
    int32_t control;
    uint32_t item;
} EquipmentSlot;

typedef struct {
    uint32_t employee;
    int32_t portrait;
    int32_t background;
    int32_t window;
    EquipmentSlot weapons[EQUIPMENT_SLOTS];
} EquipmentRow;

_Static_assert(offsetof(EquipmentRow, weapons) == 0x10, "equipment slot offset");
_Static_assert(sizeof(EquipmentRow) == 0x40, "equipment row stride");

static EquipmentRow *rows;
static const uint32_t *roster;
static void (__cdecl *free_control)(int32_t);
static int (__cdecl *destroy_window)(int32_t);
static int (__cdecl *original_refresh)(int32_t, int32_t);

static void clear_row(EquipmentRow *row)
{
    /* Weapon controls can outlive the row window. Free them explicitly while
     * the window is still valid, then release the rest of the row. */
    for (size_t i = 0; i < EQUIPMENT_SLOTS; ++i) {
        if (row->weapons[i].control >= 0)
            free_control(row->weapons[i].control);
        row->weapons[i] = (EquipmentSlot){.control = -1};
    }
    if (row->portrait >= 0)
        free_control(row->portrait);
    if (row->background >= 0)
        free_control(row->background);
    if (row->window >= 0)
        destroy_window(row->window);

    row->employee = 0;
    row->portrait = -1;
    row->background = -1;
    row->window = -1;
}

static int __cdecl refresh_equipment(int32_t form, int32_t window)
{
    for (size_t i = 0; i < EQUIPMENT_ROWS; ++i) {
        size_t member = 0;
        while (member < EQUIPMENT_ROWS && roster[member] != rows[i].employee)
            ++member;
        if (rows[i].employee && member < EQUIPMENT_ROWS)
            continue;

        /* The native refresh inserts workers into the first free row. Recycle
         * only the suffix so it can recreate controls at the correct height. */
        for (; i < EQUIPMENT_ROWS; ++i) {
            if (rows[i].employee)
                clear_row(&rows[i]);
        }
        break;
    }
    return original_refresh(form, window);
}

static uintptr_t address_operand(const uint8_t *instruction)
{
    uint32_t address;
    memcpy(&address, instruction + 1, sizeof(address));
    return address;
}

E1400_PATCH_EXPORT int __cdecl e1400_patch_apply(const E1400PatchApi *api, E1400Target target)
{
    const uint8_t *rows_operand, *roster_operand;

    if (!api || target != E1400_TARGET_GAME || api->api_version < 3 ||
        api->struct_size < offsetof(E1400PatchApi, patch_symbol) + sizeof(api->patch_symbol) ||
        !api->patch_symbol || !api->hook)
        return E1400_ERROR_ARGUMENT;

    rows_operand = api->patch_symbol(api, target, "equipment_rows_operand");
    roster_operand = api->patch_symbol(api, target, "equipment_roster_operand");
    free_control = api->patch_symbol(api, target, "ui_control_free");
    destroy_window = api->patch_symbol(api, target, "ui_window_destroy");
    if (!rows_operand || !roster_operand || !free_control || !destroy_window)
        return E1400_ERROR_SYMBOL;

    rows = (EquipmentRow *)(address_operand(rows_operand) - offsetof(EquipmentRow, background));
    roster = (const uint32_t *)address_operand(roster_operand);
    return api->hook(api, target, "equipment_refresh", refresh_equipment, (void **)&original_refresh);
}
