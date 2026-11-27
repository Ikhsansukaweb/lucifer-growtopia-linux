#ifndef ZEPHYR_CORE_H
#define ZEPHYR_CORE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t fg;
    uint16_t bg;
    uint16_t flags;
} CWorldTile;

typedef struct {
    uint16_t id;
    uint8_t count;
    bool is_equipped;
    char name[32];
} CInventoryItem;

typedef struct {
    char name[32];
    char world[32];
    char status[16];
    float x;
    float y;
    uint32_t gems;
    uint32_t level;
    uint32_t ping_ms;
    uint32_t inventory_count;
    uint32_t players_count;
} CBotInfo;

bool zephyr_init(void);
void zephyr_cleanup(void);
size_t zephyr_bot_count(void);
bool zephyr_get_bot_info(size_t index, CBotInfo* out);
bool zephyr_bot_warp(size_t index, const char* world_name);
bool zephyr_bot_chat(size_t index, const char* message);
const CWorldTile* zephyr_bot_get_tiles(size_t index);
bool zephyr_task_start(size_t index, uint32_t task_id);
bool zephyr_task_stop(size_t index);

#ifdef __cplusplus
}
#endif

#endif // ZEPHYR_CORE_H
