/**
 * @file ai_agent.c
 * @brief AI agent module implementation
 *
 * This module implements the AI agent functionality, which handles communication
 * with the Tuya AI cloud service. It processes ASR, NLG, and skill data,
 * manages audio playback, and handles various AI events.
 *
 * @copyright Copyright (c) 2021-2025 Tuya Inc. All Rights Reserved.
 *
 */

#include "tuya_cloud_types.h"

#include "tal_api.h"
#include "cJSON.h"
#include "atop_service.h"
#include "tuya_ai_agent.h"
#include "tuya_ai_input.h"
#include "tuya_ai_output.h"

#include "ai_user_event.h"
#include "ai_skill.h"

#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
#include "tdl_audio_manage.h"
#include "ai_audio_player.h"
#endif

#if defined(ENABLE_AI_MONITOR) && (ENABLE_AI_MONITOR == 1)
#include "tuya_ai_monitor.h"
#endif

/***********************************************************
************************macro define************************
***********************************************************/

/***********************************************************
***********************typedef define***********************
***********************************************************/

/***********************************************************
***********************variable define**********************
***********************************************************/

/***********************************************************
***********************function define**********************
***********************************************************/
/**
@brief Callback function for AI agent events
@param type Event type
@param ptype Packet type
@param eid Event ID
@return OPERATE_RET Operation result
*/
OPERATE_RET __ai_agent_event_cb(AI_EVENT_TYPE type, AI_PACKET_PT ptype, AI_EVENT_ID eid)
{
    PR_DEBUG("ai agent -> recv event type: %d", type);

    if (AI_EVENT_START == type) {
        if (AI_PT_AUDIO == ptype) {
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
            /* Start audio player */
            ai_audio_play_tts_stream(AI_AUDIO_PLAYER_TTS_START, (char *)eid, strlen(eid));
#endif
        }
    } else if ((AI_EVENT_CHAT_BREAK == type)) {
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
        /* Cloud break, stop audio player */
        ai_audio_player_stop();
#endif
        ai_user_event_notify(((AI_EVENT_CHAT_BREAK == type) ? \
                                  AI_USER_EVT_CHAT_BREAK : \
                                  AI_USER_EVT_SERVER_VAD),
                             NULL);

    } else if ((AI_EVENT_END == type)) {
        if (AI_PT_AUDIO == ptype) {
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
            /* Stop audio player */
            ai_audio_play_tts_stream(AI_AUDIO_PLAYER_TTS_STOP, (char *)eid, strlen(eid));
#endif
        }
    } else if (AI_EVENT_CHAT_EXIT == type) {
        /* Stop audio player */
        ai_user_event_notify(AI_USER_EVT_EXIT, NULL);
    }

    return OPRT_OK;
}

/**
@brief Callback function for receiving media attributes
@param attr Pointer to media attribute information
@return OPERATE_RET Operation result
*/
OPERATE_RET __ai_agent_media_attr_cb(AI_BIZ_ATTR_INFO_T *attr)
{
    /* PR_DEBUG(" ai agent -> recv media attr type: %d", attr->type); */
    return OPRT_OK;
}

/**
@brief Callback function for receiving media data
@param type Packet type
@param data Pointer to media data
@param len Data length
@param total_len Total data length
@return OPERATE_RET Operation result
*/
OPERATE_RET __ai_agent_media_data_cb(AI_PACKET_PT type, char *data, uint32_t len, uint32_t total_len)
{
    /* TAL_PR_NOTICE(" ai agent -> recv media type %d", type); */
    OPERATE_RET rt = OPRT_OK;
    if (type == AI_PT_AUDIO) {
#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)
        rt = ai_audio_play_tts_stream(AI_AUDIO_PLAYER_TTS_DATA, (char *)data, len);
#endif
    } else if (type == AI_PT_VIDEO) {
        /* TBD */
    } else if (type == AI_PT_IMAGE) {
        /* TBD */
    } else if (type == AI_PT_FILE) {
        /* TBD */
    }
    return rt;
}

/**
@brief Process ASR (Automatic Speech Recognition) text stream
@param root JSON root object containing ASR data
@param eof End of file flag
@return OPERATE_RET Operation result
*/
OPERATE_RET __ai_agent_asr_process(cJSON *root, bool eof)
{
    char *content = cJSON_GetStringValue(root);
    PR_NOTICE("text -> ASR result: %s", content);
    if (!content) {
        content = "";
    }

    AI_NOTIFY_TEXT_T text;
    text.data = content;
    text.datalen = strlen(content);
    text.timeindex = 0;
    ai_user_event_notify((0 == strlen(content)) ? AI_USER_EVT_ASR_EMPTY : AI_USER_EVT_ASR_OK, &text);

    return OPRT_OK;
}

/**
@brief Process NLG (Natural Language Generation) text stream
@param root JSON root object containing NLG data
@param eof End of file flag
@return OPERATE_RET Operation result
*/
OPERATE_RET __ai_agent_nlg_process(cJSON *root, bool eof)
{
    char *json_str = cJSON_PrintUnformatted(root);
    PR_NOTICE("json-str %s", json_str);
    cJSON_free(json_str);

    char *content = cJSON_GetStringValue(cJSON_GetObjectItem(root, "content"));
    if (!content) {
        content = "";
    }

    AI_NOTIFY_TEXT_T text;
    text.data = content;
    text.datalen = strlen(content);
    PR_NOTICE("text -> NLG eof: %d, content: %s, time: %d", eof, content, text.timeindex);

    // send data to register cb
    static AI_USER_EVT_TYPE_E event_type = AI_USER_EVT_TEXT_STREAM_STOP;
    // TAL_PR_DEBUG("event type %d", event_type);
    if (event_type == AI_USER_EVT_TEXT_STREAM_STOP) {
        if (eof) {
            if (strlen(content) > 0) {
                ai_user_event_notify(AI_USER_EVT_TEXT_STREAM_START, &text);
                text.data = NULL;
                text.datalen = 0;
                ai_user_event_notify(AI_USER_EVT_TEXT_STREAM_STOP, &text);
                event_type = AI_USER_EVT_TEXT_STREAM_STOP;
            }
        } else {
            ai_user_event_notify(AI_USER_EVT_TEXT_STREAM_START, &text);
            event_type = AI_USER_EVT_TEXT_STREAM_DATA;
        }
    } else {
        if (event_type == AI_USER_EVT_TEXT_STREAM_DATA) {
            ai_user_event_notify(eof ? AI_USER_EVT_TEXT_STREAM_STOP : AI_USER_EVT_TEXT_STREAM_DATA, &text);
            event_type = eof ? AI_USER_EVT_TEXT_STREAM_STOP : AI_USER_EVT_TEXT_STREAM_DATA;
        }
    }

    return OPRT_OK;
}

/**
@brief Callback function for receiving text data
@param type Text type (ASR, NLG, SKILL, etc.)
@param root JSON root object containing text data
@param eof End of file flag
@return OPERATE_RET Operation result
*/
OPERATE_RET __ai_agent_text_cb(AI_TEXT_TYPE_E type, cJSON *root, bool eof)
{
    TUYA_CHECK_NULL_RETURN(root, OPRT_INVALID_PARM);

    switch (type) {
    case AI_TEXT_ASR:
        __ai_agent_asr_process(root, eof);
        break;
    case AI_TEXT_NLG:
        __ai_agent_nlg_process(root, eof);
        break;
    case AI_TEXT_SKILL:
        ai_agent_skills_process(root, eof);
        break;
    default:
        // PR_NOTICE("ai agent -> unknown text type: %d", type);
        // char *content = cJSON_PrintUnformatted(root);
        // PR_NOTICE("text content: %s", content);
        // cJSON_free(content);
        break;
    }

    return OPRT_OK;
}

/**
@brief Callback function for receiving alert notifications
@param type Alert type
@return OPERATE_RET Operation result
*/
OPERATE_RET __ai_agent_alert_cb(AI_ALERT_TYPE_E type)
{
    /* PR_DEBUG(" ai agent -> alert type: %d", type); */
    if (type == AT_PLEASE_AGAIN || type == AT_NETWORK_CONNECTED) {
        PR_DEBUG("ignored alert: %d", type);
        return OPRT_OK;
    }

    ai_user_event_notify(AI_USER_EVT_PLAY_ALERT, (void *)type);

    return OPRT_OK;
}

/**
@brief Initialize the AI agent module
@return OPERATE_RET Operation result
*/
OPERATE_RET ai_agent_init(void)
{
    OPERATE_RET rt = OPRT_OK;
    AI_AGENT_CFG_T ai_agent_cfg = {0};

    memset(&ai_agent_cfg, 0x00, sizeof(AI_AGENT_CFG_T));

#if defined(ENABLE_COMP_AI_AUDIO) && (ENABLE_COMP_AI_AUDIO == 1)

#if defined(ENABLE_COMP_AI_AUDIO_CODEC_OPUS) && (ENABLE_COMP_AI_AUDIO_CODEC_OPUS == 1)
    ai_agent_cfg.attr.audio.codec_type = AUDIO_CODEC_OPUS;
#elif defined(ENABLE_COMP_AI_AUDIO_CODEC_SPEEX) && (ENABLE_COMP_AI_AUDIO_CODEC_SPEEX == 1)
    ai_agent_cfg.attr.audio.codec_type = AUDIO_CODEC_SPEEX;
#else
    ai_agent_cfg.attr.audio.codec_type = AUDIO_CODEC_PCM;
#endif

    TDL_AUDIO_HANDLE_T audio_hdl = NULL;
    TDL_AUDIO_INFO_T audio_info = {0};
    TUYA_CALL_ERR_RETURN(tdl_audio_find(AUDIO_CODEC_NAME, &audio_hdl));
    TUYA_CALL_ERR_RETURN(tdl_audio_get_info(audio_hdl, &audio_info));

    ai_agent_cfg.attr.audio.sample_rate = audio_info.sample_rate;
    ai_agent_cfg.attr.audio.channels = audio_info.sample_ch_num;
    ai_agent_cfg.attr.audio.bit_depth = audio_info.sample_bits;

    ai_agent_cfg.codec_enable = TRUE;
#endif

    ai_agent_cfg.output.alert_cb = __ai_agent_alert_cb;
    ai_agent_cfg.output.text_cb = __ai_agent_text_cb;
    ai_agent_cfg.output.media_data_cb = __ai_agent_media_data_cb;
    ai_agent_cfg.output.media_attr_cb = __ai_agent_media_attr_cb;
    ai_agent_cfg.output.event_cb = __ai_agent_event_cb;

    TUYA_CALL_ERR_RETURN(tuya_ai_agent_init(&ai_agent_cfg));

#if defined(ENABLE_AI_MONITOR) && (ENABLE_AI_MONITOR == 1)
    ai_monitor_config_t monitor_cfg = AI_MONITOR_CFG_DEFAULT;
    TUYA_CALL_ERR_RETURN(tuya_ai_monitor_init(&monitor_cfg));
#endif

    return rt;
}

/**
@brief Deinitialize the AI agent module
@return OPERATE_RET Operation result
*/
OPERATE_RET ai_agent_deinit(void)
{
    tuya_ai_agent_deinit();

    return OPRT_OK;
}

/**
@brief Send text input to AI agent
@param content Text content to send
@return OPERATE_RET Operation result
*/
OPERATE_RET ai_agent_send_text(char *content)
{
    OPERATE_RET rt = OPRT_OK;

    tuya_ai_input_start(true);
    TUYA_CALL_ERR_RETURN(tuya_ai_text_input((uint8_t *)content, strlen(content), strlen(content)));
    tuya_ai_input_stop();

    return rt;
}

/**
@brief Send file data to AI agent
@param data Pointer to file data
@param len File data length
@return OPERATE_RET Operation result
*/
OPERATE_RET ai_agent_send_file(uint8_t *data, uint32_t len)
{
    OPERATE_RET rt = OPRT_OK;

    tuya_ai_input_start(true);
    TUYA_CALL_ERR_RETURN(tuya_ai_file_input((uint8_t *)data, len, len));
    tuya_ai_input_stop();

    return rt;
}

/**
@brief Send image data to AI agent
@param data Pointer to image data
@param len Image data length
@return OPERATE_RET Operation result
*/
OPERATE_RET ai_agent_send_image(uint8_t *data, uint32_t len)
{
    OPERATE_RET rt = OPRT_OK;
    uint64_t timestamp = tal_system_get_millisecond();

    tuya_ai_input_start(true);
    TUYA_CALL_ERR_RETURN(tuya_ai_image_input(timestamp, (uint8_t *)data, len, len));
    tuya_ai_input_stop();

    return rt;
}

/**
@brief Request cloud alert from AI agent
@param type Alert type
@return OPERATE_RET Operation result
*/
OPERATE_RET ai_agent_cloud_alert(int type)
{
    PR_NOTICE("ai agent -> request cloud alert for %d", type);

    /*
     * Use alert input channel (AI_AGENT_SCODE_ALERT) so it won't be treated as
     * user chat text (e.g. avoid uploading "cmd:*" as ASR content).
     */
    return tuya_ai_input_alert(type, NULL);
}

/**
@brief Switch AI agent role
@param role Role name to switch to
@return OPERATE_RET Operation result
*/
OPERATE_RET ai_agent_role_switch(char *role)
{
    OPERATE_RET rt = OPRT_OK;
    cJSON *result = NULL;

    /* char *print_data = NULL; */
    char post_content[128] = {0};
    snprintf(post_content, sizeof(post_content), "{\"commandInfo\": \"%s\"}", role);

    OPERATE_RET iot_httpc_common_post(IN CONST CHAR_T *api_name, IN CONST CHAR_T *api_ver,
                                     IN CONST CHAR_T *uuid, IN CONST CHAR_T *devid,
                                     IN CHAR_T *post_data,
                                     IN CONST CHAR_T *p_head_other,
                                     OUT ty_cJSON **pp_result);
    TUYA_CALL_ERR_LOG(atop_service_comm_post_simple("thing.ai.agent.switch.role", "1.0", post_content, NULL, &result));
    TUYA_CHECK_NULL_RETURN(result, OPRT_MID_HTTP_GET_RESP_ERROR);

    /* Free resources */
    cJSON_Delete(result);

    return OPRT_OK;
}
