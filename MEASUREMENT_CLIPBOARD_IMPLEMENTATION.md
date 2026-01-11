# Measurement Clipboard Implementation Guide

## Overview
Transform chat interface into measurement extraction system with 50/50 split:
- **Top half**: Clipboard showing ONLY parsed measurements from AI
- **Bottom half**: User messages only (no AI responses)

---

## FILES TO CREATE

### 1. measurement_storage.h
**Location**: `apps/tuya.ai/your_chat_bot/include/measurement_storage.h`

```c
/**
 * @file measurement_storage.h
 * @brief Persistent storage for parsed measurements
 *
 * Stores measurement entries (type, value, unit) in flash memory
 * using Tuya's TAL KV API for persistence across reboots.
 */

#ifndef __MEASUREMENT_STORAGE_H__
#define __MEASUREMENT_STORAGE_H__

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_MEASUREMENT_ENTRIES 20
#define MEASUREMENT_TYPE_LEN 48      // "Overall Length", "Weight", etc.
#define MEASUREMENT_VALUE_LEN 32     // "16", "5.2", etc.
#define MEASUREMENT_UNIT_LEN 16      // "mm", "kg", etc.

typedef struct {
    char type[MEASUREMENT_TYPE_LEN];    // Measurement name
    char value[MEASUREMENT_VALUE_LEN];  // Numeric value
    char unit[MEASUREMENT_UNIT_LEN];    // Unit (mm, kg, etc.)
    uint32_t timestamp;                 // When it was added
    bool is_valid;                      // Entry active flag
} measurement_entry_t;

/**
 * @brief Initialize measurement storage system
 * @return OPERATE_RET
 */
OPERATE_RET measurement_storage_init(void);

/**
 * @brief Add new measurement entry
 * @param type Measurement type/name
 * @param value Numeric value
 * @param unit Unit of measurement
 * @return OPERATE_RET
 */
OPERATE_RET measurement_storage_add(const char *type, const char *value, const char *unit);

/**
 * @brief Get measurement entry by index (0 = newest)
 * @param index Entry index
 * @param entry Output entry structure
 * @return OPERATE_RET
 */
OPERATE_RET measurement_storage_get(int index, measurement_entry_t *entry);

/**
 * @brief Get total number of stored measurements
 * @return Number of entries
 */
int measurement_storage_get_count(void);

/**
 * @brief Clear all measurements from storage
 * @return OPERATE_RET
 */
OPERATE_RET measurement_storage_clear(void);

#ifdef __cplusplus
}
#endif

#endif /* __MEASUREMENT_STORAGE_H__ */
```

---

### 2. measurement_storage.c
**Location**: `apps/tuya.ai/your_chat_bot/src/measurement_storage.c`

```c
/**
 * @file measurement_storage.c
 * @brief Measurement storage implementation with flash persistence
 */

#include "measurement_storage.h"
#include "tal_kv.h"
#include "tal_api.h"
#include "tkl_memory.h"
#include <string.h>

#define MEASUREMENT_KV_KEY "measurements"

typedef struct {
    measurement_entry_t entries[MAX_MEASUREMENT_ENTRIES];
    int count;
    MUTEX_HANDLE mutex;
} measurement_storage_t;

static measurement_storage_t sg_storage = {0};

/**
 * @brief Save measurements to flash
 */
static OPERATE_RET __save_to_flash(void)
{
    tal_mutex_lock(sg_storage.mutex);

    int rt = tal_kv_set(MEASUREMENT_KV_KEY,
                       (const uint8_t *)&sg_storage.entries,
                       sizeof(sg_storage.entries));

    tal_mutex_unlock(sg_storage.mutex);

    if (rt != OPRT_OK) {
        PR_ERR("Failed to save measurements to flash: %d", rt);
        return rt;
    }

    PR_DEBUG("Measurements saved to flash (%d entries)", sg_storage.count);
    return OPRT_OK;
}

/**
 * @brief Load measurements from flash
 */
static OPERATE_RET __load_from_flash(void)
{
    uint8_t *data = NULL;
    size_t len = 0;

    int rt = tal_kv_get(MEASUREMENT_KV_KEY, &data, &len);
    if (rt != OPRT_OK || !data) {
        PR_NOTICE("No measurement data in flash (first boot)");
        return OPRT_OK; // Not an error on first boot
    }

    tal_mutex_lock(sg_storage.mutex);

    if (len == sizeof(sg_storage.entries)) {
        memcpy(&sg_storage.entries, data, len);

        // Count valid entries
        sg_storage.count = 0;
        for (int i = 0; i < MAX_MEASUREMENT_ENTRIES; i++) {
            if (sg_storage.entries[i].is_valid) {
                sg_storage.count++;
            } else {
                break; // Stop at first invalid entry (array is ordered)
            }
        }
    }

    tal_mutex_unlock(sg_storage.mutex);
    tal_kv_free(data);

    PR_NOTICE("Measurements loaded from flash: %d entries", sg_storage.count);
    return OPRT_OK;
}

/**
 * @brief Initialize measurement storage
 */
OPERATE_RET measurement_storage_init(void)
{
    memset(&sg_storage, 0, sizeof(measurement_storage_t));

    // Create mutex for thread-safe access
    if (OPRT_OK != tal_mutex_create_init(&sg_storage.mutex)) {
        PR_ERR("Failed to create measurement storage mutex");
        return OPRT_COM_ERROR;
    }

    // Load from flash
    __load_from_flash();

    PR_NOTICE("Measurement storage initialized, loaded %d entries", sg_storage.count);
    return OPRT_OK;
}

/**
 * @brief Add new measurement entry
 */
OPERATE_RET measurement_storage_add(const char *type, const char *value, const char *unit)
{
    if (!type || !value || !unit) {
        return OPRT_INVALID_PARM;
    }

    tal_mutex_lock(sg_storage.mutex);

    // Shift all entries down to make room at index 0
    if (sg_storage.count >= MAX_MEASUREMENT_ENTRIES) {
        // At capacity - remove oldest (last entry)
        sg_storage.count = MAX_MEASUREMENT_ENTRIES - 1;
    }

    // Shift entries down
    for (int i = sg_storage.count; i > 0; i--) {
        memcpy(&sg_storage.entries[i], &sg_storage.entries[i - 1], sizeof(measurement_entry_t));
    }

    // Add new entry at index 0
    strncpy(sg_storage.entries[0].type, type, MEASUREMENT_TYPE_LEN - 1);
    sg_storage.entries[0].type[MEASUREMENT_TYPE_LEN - 1] = '\0';

    strncpy(sg_storage.entries[0].value, value, MEASUREMENT_VALUE_LEN - 1);
    sg_storage.entries[0].value[MEASUREMENT_VALUE_LEN - 1] = '\0';

    strncpy(sg_storage.entries[0].unit, unit, MEASUREMENT_UNIT_LEN - 1);
    sg_storage.entries[0].unit[MEASUREMENT_UNIT_LEN - 1] = '\0';

    sg_storage.entries[0].timestamp = (uint32_t)tal_time_get_posix();
    sg_storage.entries[0].is_valid = true;

    sg_storage.count++;

    tal_mutex_unlock(sg_storage.mutex);

    // Auto-save to flash
    __save_to_flash();

    PR_DEBUG("Measurement added: %s: %s%s", type, value, unit);
    return OPRT_OK;
}

/**
 * @brief Get measurement entry by index (0 = newest)
 */
OPERATE_RET measurement_storage_get(int index, measurement_entry_t *entry)
{
    if (!entry || index < 0 || index >= sg_storage.count) {
        return OPRT_INVALID_PARM;
    }

    tal_mutex_lock(sg_storage.mutex);

    if (!sg_storage.entries[index].is_valid) {
        tal_mutex_unlock(sg_storage.mutex);
        return OPRT_COM_ERROR;
    }

    memcpy(entry, &sg_storage.entries[index], sizeof(measurement_entry_t));

    tal_mutex_unlock(sg_storage.mutex);
    return OPRT_OK;
}

/**
 * @brief Get total number of measurements
 */
int measurement_storage_get_count(void)
{
    return sg_storage.count;
}

/**
 * @brief Clear all measurements
 */
OPERATE_RET measurement_storage_clear(void)
{
    tal_mutex_lock(sg_storage.mutex);

    memset(&sg_storage.entries, 0, sizeof(sg_storage.entries));
    sg_storage.count = 0;

    tal_mutex_unlock(sg_storage.mutex);

    // Clear from flash
    tal_kv_del(MEASUREMENT_KV_KEY);

    PR_NOTICE("Measurements cleared");
    return OPRT_OK;
}
```

---

### 3. measurement_parser.h
**Location**: `apps/tuya.ai/your_chat_bot/include/measurement_parser.h`

```c
/**
 * @file measurement_parser.h
 * @brief Parser for extracting measurements from AI text responses
 *
 * Supports multiple measurement formats:
 * 1. "key=value+unit" (e.g., "Overall Length=16mm")
 * 2. "key: value+unit" (e.g., "Weight: 5.2kg")
 * 3. "value+unit" standalone (e.g., "100lb")
 */

#ifndef __MEASUREMENT_PARSER_H__
#define __MEASUREMENT_PARSER_H__

#include "tuya_cloud_types.h"
#include "measurement_storage.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_MEASUREMENTS_PER_RESPONSE 10

typedef struct {
    char type[MEASUREMENT_TYPE_LEN];
    char value[MEASUREMENT_VALUE_LEN];
    char unit[MEASUREMENT_UNIT_LEN];
} parsed_measurement_t;

typedef struct {
    parsed_measurement_t items[MAX_MEASUREMENTS_PER_RESPONSE];
    int count;
} measurement_parse_result_t;

/**
 * @brief Parse AI response text for measurements
 * @param ai_response AI response text
 * @param result Output structure with parsed measurements
 * @return OPRT_OK if measurements found, OPRT_COM_ERROR if none
 */
OPERATE_RET measurement_parser_parse(const char *ai_response, measurement_parse_result_t *result);

#ifdef __cplusplus
}
#endif

#endif /* __MEASUREMENT_PARSER_H__ */
```

---

### 4. measurement_parser.c
**Location**: `apps/tuya.ai/your_chat_bot/src/measurement_parser.c`

```c
/**
 * @file measurement_parser.c
 * @brief Measurement parser implementation
 */

#include "measurement_parser.h"
#include "tal_log.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>

// Supported measurement units
static const char *UNITS[] = {
    "mm", "cm", "m", "km", "in", "ft", "yd",        // Length
    "kg", "g", "lb", "oz",                          // Weight
    "ml", "L", "gal",                               // Volume
    NULL
};

/**
 * @brief Check if string starts with a unit
 */
static const char *__find_unit(const char *text)
{
    for (int i = 0; UNITS[i] != NULL; i++) {
        int unit_len = strlen(UNITS[i]);
        if (strncmp(text, UNITS[i], unit_len) == 0) {
            // Verify next char is not alphanumeric (avoid matching "mm" in "mmm")
            char next = text[unit_len];
            if (!isalnum((unsigned char)next) || next == '\0') {
                return UNITS[i];
            }
        }
    }
    return NULL;
}

/**
 * @brief Extract measurement type (words before = or :)
 */
static void __extract_type(const char *text, const char *num_start, char *type_out, int max_len)
{
    const char *type_end = num_start;

    // Look backwards for = or : delimiter
    const char *delim = NULL;
    for (const char *p = num_start - 1; p >= text && p > num_start - 50; p--) {
        if (*p == '=' || *p == ':') {
            delim = p;
            break;
        }
    }

    if (delim) {
        // Extract type between text start and delimiter
        const char *type_start = delim - 1;

        // Skip whitespace before delimiter
        while (type_start >= text && isspace((unsigned char)*type_start)) {
            type_start--;
        }

        // Find start of type (word boundary)
        while (type_start > text && (isalnum((unsigned char)*(type_start - 1)) || *(type_start - 1) == ' ')) {
            type_start--;
        }

        // Skip leading whitespace
        while (type_start < delim && isspace((unsigned char)*type_start)) {
            type_start++;
        }

        // Copy type
        int len = (type_start <= type_end) ? (type_end - type_start) : 0;
        if (len > 0 && len < max_len - 1) {
            strncpy(type_out, type_start, len);
            type_out[len] = '\0';

            // Trim trailing whitespace
            for (int i = len - 1; i >= 0 && isspace((unsigned char)type_out[i]); i--) {
                type_out[i] = '\0';
            }
        } else {
            strcpy(type_out, "Measurement");
        }
    } else {
        // No delimiter found - use default
        strcpy(type_out, "Measurement");
    }
}

/**
 * @brief Parse AI response for measurements
 */
OPERATE_RET measurement_parser_parse(const char *ai_response, measurement_parse_result_t *result)
{
    if (!ai_response || !result) {
        return OPRT_INVALID_PARM;
    }

    memset(result, 0, sizeof(measurement_parse_result_t));

    const char *pos = ai_response;

    while (*pos && result->count < MAX_MEASUREMENTS_PER_RESPONSE) {
        // Look for number sequences
        if (isdigit((unsigned char)*pos) || (*pos == '.' && pos > ai_response && isdigit((unsigned char)*(pos - 1)))) {
            // Found start of number
            const char *num_start = pos;
            char value_buf[MEASUREMENT_VALUE_LEN];
            int value_idx = 0;

            // Extract number (including decimal point)
            while (*pos && (isdigit((unsigned char)*pos) || *pos == '.') && value_idx < MEASUREMENT_VALUE_LEN - 1) {
                value_buf[value_idx++] = *pos++;
            }
            value_buf[value_idx] = '\0';

            // Skip whitespace after number
            while (*pos && isspace((unsigned char)*pos)) {
                pos++;
            }

            // Check if followed by unit
            const char *unit = __find_unit(pos);
            if (unit) {
                // Found measurement!
                parsed_measurement_t *m = &result->items[result->count];

                // Extract type
                __extract_type(ai_response, num_start, m->type, MEASUREMENT_TYPE_LEN);

                // Copy value
                strncpy(m->value, value_buf, MEASUREMENT_VALUE_LEN - 1);
                m->value[MEASUREMENT_VALUE_LEN - 1] = '\0';

                // Copy unit
                strncpy(m->unit, unit, MEASUREMENT_UNIT_LEN - 1);
                m->unit[MEASUREMENT_UNIT_LEN - 1] = '\0';

                result->count++;

                PR_DEBUG("Parsed measurement: %s: %s%s", m->type, m->value, m->unit);

                // Skip past unit
                pos += strlen(unit);
                continue;
            }
        }
        pos++;
    }

    if (result->count > 0) {
        PR_NOTICE("Parsed %d measurements from AI response", result->count);
        return OPRT_OK;
    } else {
        PR_DEBUG("No measurements found in AI response");
        return OPRT_COM_ERROR;
    }
}
```

---

## FILES TO MODIFY

### 5. ui_wechat.c - CHANGES NEEDED

**File**: `apps/tuya.ai/your_chat_bot/src/display/ui/ui_wechat.c`

**ADD INCLUDES** (after existing includes, around line 26):
```c
#include "measurement_storage.h"
#include <time.h>
```

**MODIFY APP_UI_T STRUCT** (around line 39):
```c
typedef struct {
    lv_style_t style_avatar;
    lv_style_t style_ai_bubble;
    lv_style_t style_user_bubble;
    lv_style_t style_measurement_card;  // ADD THIS LINE

    lv_obj_t *container;
    lv_obj_t *status_bar;
    lv_obj_t *measurement_area;         // ADD THIS LINE
    lv_obj_t *content;
    lv_obj_t *emotion_label;
    // ... rest unchanged
} APP_UI_T;
```

**ADD MEASUREMENT CARD STYLE** (in `__ui_styles_init()` function, around line 128):
```c
lv_style_init(&sg_ui.ui.style_measurement_card);
lv_style_set_bg_color(&sg_ui.ui.style_measurement_card, lv_color_white());
lv_style_set_bg_opa(&sg_ui.ui.style_measurement_card, LV_OPA_COVER);
lv_style_set_radius(&sg_ui.ui.style_measurement_card, 6);
lv_style_set_pad_all(&sg_ui.ui.style_measurement_card, 8);
lv_style_set_border_width(&sg_ui.ui.style_measurement_card, 1);
lv_style_set_border_color(&sg_ui.ui.style_measurement_card, lv_color_hex(0xDDDDDD));
lv_style_set_shadow_width(&sg_ui.ui.style_measurement_card, 4);
lv_style_set_shadow_color(&sg_ui.ui.style_measurement_card, lv_color_hex(0xCCCCCC));
```

**SPLIT UI LAYOUT** (in `ui_init()` function, REPLACE content creation around line 205):
```c
// Calculate split heights
int32_t remaining_h = LV_VER_RES - 40;
int32_t half_h = remaining_h / 2;

// Measurement area (top half)
sg_ui.ui.measurement_area = lv_obj_create(sg_ui.ui.container);
lv_obj_set_size(sg_ui.ui.measurement_area, LV_HOR_RES, half_h);
lv_obj_set_flex_flow(sg_ui.ui.measurement_area, LV_FLEX_FLOW_COLUMN);
lv_obj_set_scroll_dir(sg_ui.ui.measurement_area, LV_DIR_VER);
lv_obj_set_scrollbar_mode(sg_ui.ui.measurement_area, LV_SCROLLBAR_MODE_AUTO);
lv_obj_set_style_bg_color(sg_ui.ui.measurement_area, lv_color_hex(0xF5F5F5), 0);
lv_obj_set_style_pad_all(sg_ui.ui.measurement_area, 5, 0);

// Load measurement history from storage
int count = measurement_storage_get_count();
for (int i = count - 1; i >= 0; i--) {
    measurement_entry_t entry;
    if (OPRT_OK == measurement_storage_get(i, &entry)) {
        ui_measurement_add(entry.type, entry.value, entry.unit);
    }
}

// Chat area (bottom half - content)
sg_ui.ui.content = lv_obj_create(sg_ui.ui.container);
lv_obj_set_size(sg_ui.ui.content, LV_HOR_RES, half_h);
lv_obj_set_flex_flow(sg_ui.ui.content, LV_FLEX_FLOW_COLUMN);
lv_obj_set_scroll_dir(sg_ui.ui.content, LV_DIR_VER);
lv_obj_set_scrollbar_mode(sg_ui.ui.content, LV_SCROLLBAR_MODE_OFF);
lv_obj_set_style_bg_opa(sg_ui.ui.content, LV_OPA_TRANSP, 0);
```

**ADD MEASUREMENT DISPLAY FUNCTIONS** (after ui_init() function, around line 238):
```c
/**
 * @brief Add measurement to display area
 */
void ui_measurement_add(const char *type, const char *value, const char *unit)
{
    if (!sg_ui.ui.measurement_area || !type || !value || !unit) {
        return;
    }

    // Limit to MAX_MEASUREMENT_ENTRIES visible cards
    uint32_t child_count = lv_obj_get_child_cnt(sg_ui.ui.measurement_area);
    if (child_count >= MAX_MEASUREMENT_ENTRIES) {
        lv_obj_t *last = lv_obj_get_child(sg_ui.ui.measurement_area, child_count - 1);
        if (last) {
            lv_obj_del(last);
        }
    }

    // Create measurement card
    lv_obj_t *card = lv_obj_create(sg_ui.ui.measurement_area);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_add_style(card, &sg_ui.ui.style_measurement_card, 0);
    lv_obj_move_to_index(card, 0); // Add to top (newest first)

    // Measurement text (format: "Type: Value+Unit")
    lv_obj_t *label = lv_label_create(card);
    char text[128];
    snprintf(text, sizeof(text), "%s: %s%s", type, value, unit);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, sg_ui.font.text, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);

    // Timestamp (small, gray, top-right)
    lv_obj_t *ts_label = lv_label_create(card);
    time_t now = tal_time_get_posix();
    struct tm *tm_info = localtime(&now);
    char ts_text[16];
    strftime(ts_text, sizeof(ts_text), "%H:%M:%S", tm_info);
    lv_label_set_text(ts_label, ts_text);
    lv_obj_set_style_text_color(ts_label, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(ts_label, sg_ui.font.text, 0);
    lv_obj_align(ts_label, LV_ALIGN_TOP_RIGHT, 0, 0);

    // Scroll to top to show newest measurement
    lv_obj_scroll_to_view(card, LV_ANIM_ON);
}

/**
 * @brief Display "No measurements found" message
 */
void ui_measurement_add_none(void)
{
    if (!sg_ui.ui.measurement_area) {
        return;
    }

    // Limit cards
    uint32_t child_count = lv_obj_get_child_cnt(sg_ui.ui.measurement_area);
    if (child_count >= MAX_MEASUREMENT_ENTRIES) {
        lv_obj_t *last = lv_obj_get_child(sg_ui.ui.measurement_area, child_count - 1);
        if (last) {
            lv_obj_del(last);
        }
    }

    // Create card
    lv_obj_t *card = lv_obj_create(sg_ui.ui.measurement_area);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_add_style(card, &sg_ui.ui.style_measurement_card, 0);
    lv_obj_move_to_index(card, 0);

    // "No measurements found" text (gray, centered)
    lv_obj_t *label = lv_label_create(card);
    lv_label_set_text(label, "No measurements found");
    lv_obj_set_style_text_color(label, lv_color_hex(0x999999), 0);
    lv_obj_set_style_text_font(label, sg_ui.font.text, 0);
    lv_obj_center(label);

    // Timestamp
    lv_obj_t *ts_label = lv_label_create(card);
    time_t now = tal_time_get_posix();
    struct tm *tm_info = localtime(&now);
    char ts_text[16];
    strftime(ts_text, sizeof(ts_text), "%H:%M:%S", tm_info);
    lv_label_set_text(ts_label, ts_text);
    lv_obj_set_style_text_color(ts_label, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(ts_label, sg_ui.font.text, 0);
    lv_obj_align(ts_label, LV_ALIGN_TOP_RIGHT, 0, 0);

    lv_obj_scroll_to_view(card, LV_ANIM_ON);
}

/**
 * @brief Clear all measurement cards from display
 */
void ui_measurement_clear(void)
{
    if (!sg_ui.ui.measurement_area) {
        return;
    }

    lv_obj_clean(sg_ui.ui.measurement_area);
}
```

---

### 6. app_display.c - CHANGES NEEDED

**File**: `apps/tuya.ai/your_chat_bot/src/display/app_display.c`

**ADD INCLUDES** (after ui_display.h include, around line 22):
```c
#include "measurement_parser.h"
#include "measurement_storage.h"
```

**MODIFY TUYA_DISPLAY_T STRUCT** (around line 46):
```c
typedef struct {
    QUEUE_HANDLE queue_hdl;
    THREAD_HANDLE thrd_hdl;

    UI_FONT_T ui_font;

    // Stream buffer for accumulating AI responses
    char *stream_buffer;      // ADD THIS
    int stream_buf_len;       // ADD THIS
} TUYA_DISPLAY_T;
```

**MODIFY MESSAGE HANDLING** (in `__app_display_msg_handle()`, REPLACE AI message cases around line 185):
```c
    case TY_DISPLAY_TP_ASSISTANT_MSG: {
        // Parse AI response for measurements
        measurement_parse_result_t parse_result;
        OPERATE_RET rt = measurement_parser_parse(msg_data->data, &parse_result);

        if (rt == OPRT_OK && parse_result.count > 0) {
            // Add each parsed measurement to UI and storage
            for (int i = 0; i < parse_result.count; i++) {
                ui_measurement_add(parse_result.items[i].type,
                                 parse_result.items[i].value,
                                 parse_result.items[i].unit);
                measurement_storage_add(parse_result.items[i].type,
                                      parse_result.items[i].value,
                                      parse_result.items[i].unit);
            }
        } else {
            // No measurements found in AI response
            ui_measurement_add_none();
        }
        // DO NOT call ui_set_assistant_msg() - AI responses don't go to chat area
    } break;
```

**MODIFY STREAMING CASES** (if ENABLE_GUI_STREAM_AI_TEXT is enabled, REPLACE around line 213):
```c
#if defined(ENABLE_GUI_STREAM_AI_TEXT) && (ENABLE_GUI_STREAM_AI_TEXT == 1)
    case TY_DISPLAY_TP_ASSISTANT_MSG_STREAM_START: {
        // Allocate buffer for accumulating streaming text
        if (!sg_display.stream_buffer) {
            sg_display.stream_buffer = tkl_system_psram_malloc(2048);
            if (!sg_display.stream_buffer) {
                PR_ERR("Failed to allocate stream buffer");
                break;
            }
        }
        sg_display.stream_buf_len = 0;
        sg_display.stream_buffer[0] = '\0';
    } break;
    case TY_DISPLAY_TP_ASSISTANT_MSG_STREAM_DATA: {
        // Accumulate streaming data (don't display yet)
        if (sg_display.stream_buffer && msg_data->data) {
            int remaining = 2048 - sg_display.stream_buf_len - 1;
            if (remaining > 0) {
                strncat(sg_display.stream_buffer, msg_data->data, remaining);
                sg_display.stream_buf_len = strlen(sg_display.stream_buffer);
            }
        }
    } break;
    case TY_DISPLAY_TP_ASSISTANT_MSG_STREAM_END: {
        // Parse complete accumulated message for measurements
        if (sg_display.stream_buffer && sg_display.stream_buf_len > 0) {
            measurement_parse_result_t result;
            OPERATE_RET rt = measurement_parser_parse(sg_display.stream_buffer, &result);

            if (rt == OPRT_OK && result.count > 0) {
                for (int i = 0; i < result.count; i++) {
                    ui_measurement_add(result.items[i].type,
                                     result.items[i].value,
                                     result.items[i].unit);
                    measurement_storage_add(result.items[i].type,
                                          result.items[i].value,
                                          result.items[i].unit);
                }
            } else {
                ui_measurement_add_none();
            }
        }
        sg_display.stream_buf_len = 0;
    } break;
    case TY_DISPLAY_TP_ASSISTANT_MSG_STREAM_INTERRUPT: {
        // Clear stream buffer on interrupt
        sg_display.stream_buf_len = 0;
        if (sg_display.stream_buffer) {
            sg_display.stream_buffer[0] = '\0';
        }
    } break;
#endif
```

**INITIALIZE MEASUREMENT STORAGE** (in `app_display_init()`, after lvgl init around line 341):
```c
    // Initialize measurement storage
    TUYA_CALL_ERR_RETURN(measurement_storage_init());
    PR_DEBUG("measurement storage init success");
```

---

### 7. ui_display.h - CHANGES NEEDED

**File**: `apps/tuya.ai/your_chat_bot/src/display/ui/ui_display.h`

**ADD FUNCTION DECLARATIONS** (after ui_set_status_bar_pad, around line 74):
```c
void ui_measurement_add(const char *type, const char *value, const char *unit);

void ui_measurement_add_none(void);

void ui_measurement_clear(void);
```

---

## BUILD INSTRUCTIONS

```powershell
cd C:\Users\PC\Desktop\Tuya\TuyaOpen2\TuyaOpen
python tos.py build
```

---

## CRITICAL NOTES

1. **MUTEX TYPE**: Use `MUTEX_HANDLE` (NOT `TKL_MUTEX_HANDLE`)
2. **CTYPE FUNCTIONS**: Always cast to `unsigned char`: `isdigit((unsigned char)*pos)`
3. **INCLUDES**: Need `<time.h>` in ui_wechat.c for localtime/strftime
4. **FONT**: Use `sg_ui.font.text` (no `.small` exists in UI_FONT_T)
5. **DELETE OLD FILES**: Remove any clipboard_manager.c/h files if they exist

---

## SUPPORTED UNITS

- **Length**: mm, cm, m, km, in, ft, yd
- **Weight**: kg, g, lb, oz
- **Volume**: ml, L, gal

---

## PARSING FORMATS

1. `"Overall Length=16mm"` → Type="Overall Length", Value="16", Unit="mm"
2. `"Weight: 5.2kg"` → Type="Weight", Value="5.2", Unit="kg"
3. `"100lb"` → Type="Measurement", Value="100", Unit="lb"

---

## MEMORY USAGE

- **Per entry**: 96 bytes
- **Max 20 entries**: 1.92KB flash
- **Thread-safe**: Mutex protected

---

END OF GUIDE
