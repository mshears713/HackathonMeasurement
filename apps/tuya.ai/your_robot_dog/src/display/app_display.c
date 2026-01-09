/**
 * @file app_display.c
 * @author Tuya Inc.
 * @brief Handle display initialization and message processing
 *
 * This source file provides the implementation for initializing the display system,
 * creating a message queue, and handling display messages in a separate task.
 * It includes functions to initialize the display, send messages to the display,
 * and manage the display task.
 *
 * @copyright Copyright (c) 2021-2025 Tuya Inc. All Rights Reserved.
 *
 */

#include "tuya_cloud_types.h"

#include "app_display.h"
#include "tuya_lvgl.h"

#include "tal_log.h"
#include "tal_queue.h"
#include "tal_thread.h"

#include "tkl_memory.h"

#include "tuya_ai_display.h"

 /***********************************************************
 *********************** macro define ***********************
 ***********************************************************/

/***********************************************************
************************macro define************************
***********************************************************/

/***********************************************************
***********************typedef define***********************
***********************************************************/
/* Use unified display message type from tuya_ai_display.h */
typedef TY_DISPLAY_MSG_T DISPLAY_MSG_T;

typedef struct {
    QUEUE_HANDLE queue_hdl;
    THREAD_HANDLE thrd_hdl;
} TUYA_DISPLAY_T;

/* robot ui initializer provided in robot_app.c */
void tuya_robot_init(void);
/* robot ui app handler provided in robot_app.c */
void tuya_robot_app(TY_DISPLAY_MSG_T *msg);

static TUYA_DISPLAY_T sg_display = {0};

static void __chat_bot_ui_task(void *args)
{
    DISPLAY_MSG_T msg_data = {0};

    (void)args;

    tuya_lvgl_mutex_lock();
    tuya_robot_init();
    tuya_lvgl_mutex_unlock();
    PR_DEBUG("ui init success");

    for (;;) {
        memset(&msg_data, 0, sizeof(DISPLAY_MSG_T));
        tal_queue_fetch(sg_display.queue_hdl, &msg_data, 0xFFFFFFFF);
        tuya_lvgl_mutex_lock();
        tuya_robot_app(&msg_data);
        tuya_lvgl_mutex_unlock();
        if (msg_data.data) {
            tkl_system_psram_free(msg_data.data);
        }
        msg_data.data = NULL;
    }
}

/**
 * @brief Initialize the display system
 *
 * @param None
 * @return OPERATE_RET Initialization result, OPRT_OK indicates success
 */
OPERATE_RET app_display_init(void)
{
    OPERATE_RET rt = OPRT_OK;

    memset(&sg_display, 0, sizeof(TUYA_DISPLAY_T));

    // lvgl initialization
    TUYA_CALL_ERR_RETURN(tuya_lvgl_init());
    PR_DEBUG("lvgl init success");
    
    TUYA_CALL_ERR_RETURN(tal_queue_create_init(&sg_display.queue_hdl, sizeof(DISPLAY_MSG_T), 8));
    THREAD_CFG_T cfg = {
        .thrdname = "chat_ui",
        .priority = THREAD_PRIO_2,
        .stackDepth = 1024 * 4,
    };
    TUYA_CALL_ERR_RETURN(tal_thread_create_and_start(&sg_display.thrd_hdl, NULL, NULL, __chat_bot_ui_task, NULL, &cfg));
    PR_DEBUG("chat bot ui task create success");

    return rt;
}

/**
 * @brief Send display message to the display system
 *
 * @param tp Type of the display message
 * @param data Pointer to the message data
 * @param len Length of the message data
 * @return OPERATE_RET Result of sending the message, OPRT_OK indicates success
 */
OPERATE_RET app_display_send_msg(TY_DISPLAY_TYPE_E tp, uint8_t *data, int len)
{
    DISPLAY_MSG_T msg_data;

    msg_data.type = tp;
    msg_data.len = len;
    if (len && data != NULL) {
        msg_data.data = (char *)tkl_system_psram_malloc(len + 1);
        if (NULL == msg_data.data) {
            return OPRT_MALLOC_FAILED;
        }
        memcpy(msg_data.data, data, len);
        ((char *)msg_data.data)[len] = 0; 
    } else {
        msg_data.data = NULL;
    }

    tal_queue_post(sg_display.queue_hdl, &msg_data, 0xFFFFFFFF);

    return OPRT_OK;
}