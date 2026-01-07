#include "tal_api.h"

#include "netmgr.h"
#include "tkl_fs.h"

#include "ai_chat_main.h"
#include "app_chat_bot.h"

#include "app_battery.h"

#if defined(ENABLE_CHAT_DISPLAY) && (ENABLE_CHAT_DISPLAY == 1)
#include "app_display.h"
#endif

#if defined(ENABLE_DOG_ACTION) && (ENABLE_DOG_ACTION == 1)
#include "servo_ctrl/servo_ctrl.h"
#include "servo_ctrl/tuya_robot_actions.h"
#endif

#if defined(ENABLE_WIFI) && (ENABLE_WIFI == 1)
#include "tkl_wifi.h"
#endif

/***********************************************************
************************macro define************************
***********************************************************/
#define PRINTF_FREE_HEAP_TTIME (10 * 1000)

/***********************************************************
***********************variable define**********************
***********************************************************/
static TIMER_ID sg_printf_heap_tm;

/***********************************************************
***********************function define**********************
***********************************************************/
static void __printf_free_heap_tm_cb(TIMER_ID timer_id, void *arg)
{
    (void)timer_id;
    (void)arg;

    uint32_t free_heap = tal_system_get_free_heap_size();
    PR_INFO("Free heap size:%d", free_heap);
}

static void __ai_chat_handle_event(AI_NOTIFY_EVENT_T *event)
{
    (void)event;
}

OPERATE_RET app_chat_bot_init(void)
{
    OPERATE_RET rt = OPRT_OK;

    rt = tkl_fs_mount("/", DEV_INNER_FLASH);
    if (rt != OPRT_OK) {
        PR_ERR("mount fs failed ");
    }

#if defined(ENABLE_CHAT_DISPLAY) && (ENABLE_CHAT_DISPLAY == 1)
    app_display_init();
#endif

    /* Battery detection (ADC + charge pin) */
    TUYA_CALL_ERR_RETURN(app_battery_init());

#if defined(ENABLE_DOG_ACTION) && (ENABLE_DOG_ACTION == 1)
    TUYA_CALL_ERR_RETURN(robot_action_thread_init());
    TUYA_CALL_ERR_RETURN(robot_action_add_action(ROBOT_ACTION_STAND));
#endif

    AI_CHAT_MODE_CFG_T ai_chat_cfg = {
        .default_mode = AI_CHAT_MODE_FREE,
        .default_vol = 70,
        .evt_cb = __ai_chat_handle_event,
    };

    TUYA_CALL_ERR_RETURN(ai_chat_init(&ai_chat_cfg));

    tal_sw_timer_create(__printf_free_heap_tm_cb, NULL, &sg_printf_heap_tm);
    tal_sw_timer_start(sg_printf_heap_tm, PRINTF_FREE_HEAP_TTIME, TAL_TIMER_CYCLE);

    return OPRT_OK;
}
