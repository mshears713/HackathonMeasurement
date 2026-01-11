# Hardware Setup & Configuration Guide

## DEVICE CREDENTIALS (CRITICAL - MUST CONFIGURE)

### Tuya Device Registration
- **UUID**: `uuid8c8f65d1f1e8`
- **AuthKey**: `bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn`
- **PID**: `swdqse2rvubela4c`

### WiFi Configuration
**IMPORTANT**: Update these in your configuration files!
- **SSID**: `your_network_name`
- **Password**: `your_network_password`

---

## HARDWARE SPECIFICATIONS

### Board Details
- **Model**: Tuya T5 AI Board
- **Module**: T5-E1-IPEX
- **CPU**: ARMv8-M Star CPU @ 480 MHz
- **RAM**: 512KB SRAM + 8MB PSRAM
- **Flash**: 16MB
- **Display**: ILI9488 3.5" LCD Touch Screen (320×480 resolution)
- **Touch Controller**: GT1151QM

### COM Port Configuration
- **Flash Port**: COM9
- **Log Monitor Port**: COM8

---

## PROJECT CONFIGURATION FILES

### 1. Device Configuration (tuya_config.h or similar)

Look for a configuration file in your project (often in `include/` or root directory) that contains device credentials. You need to set:

```c
// Device credentials
#define TUYA_DEVICE_UUID        "uuid8c8f65d1f1e8"
#define TUYA_DEVICE_AUTHKEY     "bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn"
#define TUYA_PRODUCT_ID         "swdqse2rvubela4c"
```

### 2. WiFi Configuration

Find the WiFi configuration file (usually in project settings or a config header):

```c
// WiFi Settings
#define WIFI_SSID               "YOUR_NETWORK_NAME"
#define WIFI_PASSWORD           "YOUR_NETWORK_PASSWORD"
```

### 3. Board Configuration (CMakeLists.txt or board config)

Ensure these board-specific settings are configured:

```cmake
# Board selection
set(BOARD_CHOICE_TUYA_T5AI_BOARD ON)

# Display configuration
set(CONFIG_ENABLE_CHAT_DISPLAY "y")
set(ENABLE_GUI_WECHAT 1)

# LCD Driver
set(LCD_DRIVER ILI9488)
set(TOUCH_DRIVER GT1151QM)

# Screen Resolution
set(LV_HOR_RES 320)
set(LV_VER_RES 480)
```

---

## BUILD & FLASH COMMANDS

### Step 1: Navigate to Project
```powershell
cd C:\Users\PC\Desktop\Tuya\TuyaOpen2\TuyaOpen\apps\tuya.ai\your_chat_bot
```

### Step 2: Configure (if needed)
```powershell
python tos.py menuconfig
```

### Step 3: Build
```powershell
cd C:\Users\PC\Desktop\Tuya\TuyaOpen2\TuyaOpen
python tos.py build
```

### Step 4: Flash to Device
```powershell
python tos.py flash -p COM9
```

### Step 5: Monitor Logs
```powershell
python tos.py monitor -p COM8
```

### Combined Flash + Monitor
```powershell
python tos.py flash -p COM9 monitor -p COM8
```

---

## LANGUAGE CONFIGURATION (Already Changed to English)

The project was originally in Chinese. We've already converted to English:

### English Language Files
- **Location**: `apps/tuya.ai/your_chat_bot/assets/lang/en-US/language.json`
- **Generated Header**: `apps/tuya.ai/your_chat_bot/assets/lang_config.h`

### Voice Media Files
- **Include File**: Changed from `media_src_zh.h` to `media_src_en.h`
- **Location**: `apps/tuya.ai/your_chat_bot/src/app_chat_bot.c` (line 26)

### Status Bar Text (All in English now)
- "Listening..."
- "Speaking..."
- "Standby"
- "Network connected"
- etc.

---

## CRITICAL FILES LOCATION REFERENCE

### Main Application Files
```
TuyaOpen/
├── apps/tuya.ai/your_chat_bot/
│   ├── src/
│   │   ├── app_chat_bot.c              # Main application (media include changed)
│   │   ├── measurement_storage.c       # NEW - Measurement storage
│   │   ├── measurement_parser.c        # NEW - Measurement parser
│   │   └── display/
│   │       ├── app_display.c           # MODIFIED - Routing logic
│   │       └── ui/
│   │           ├── ui_wechat.c         # MODIFIED - UI layout & functions
│   │           └── ui_display.h        # MODIFIED - Function declarations
│   ├── include/
│   │   ├── measurement_storage.h       # NEW - Storage API
│   │   └── measurement_parser.h        # NEW - Parser API
│   ├── assets/
│   │   ├── lang_config.h               # MODIFIED - English language
│   │   └── lang/
│   │       └── en-US/
│   │           └── language.json       # CREATED - English strings
│   └── CMakeLists.txt
```

---

## TYPICAL PROJECT SETUP WORKFLOW (FRESH REPO)

### 1. Clone Repository
```powershell
cd C:\Users\PC\Desktop\Tuya
git clone [repository_url] TuyaOpen_Fresh
cd TuyaOpen_Fresh
```

### 2. Locate Configuration Files
Look for these files to update credentials:
- `apps/tuya.ai/your_chat_bot/include/tuya_config.h` (or similar)
- `apps/tuya.ai/your_chat_bot/src/app_chat_bot.c`
- Project root `CMakeLists.txt` or `project.yaml`

### 3. Update Device Credentials
Search for and update:
- UUID
- AuthKey
- PID
- WiFi SSID
- WiFi Password

### 4. Apply Measurement Clipboard Changes
Follow the `MEASUREMENT_CLIPBOARD_IMPLEMENTATION.md` guide:
- Create 4 new files (measurement_storage.h/.c, measurement_parser.h/.c)
- Modify 3 existing files (ui_wechat.c, app_display.c, ui_display.h)

### 5. Verify Language Settings
Ensure these files reference English:
- `app_chat_bot.c` should include `media_src_en.h`
- `lang_config.h` should have English strings
- `language.json` exists in `assets/lang/en-US/`

### 6. Build and Flash
```powershell
python tos.py build
python tos.py flash -p COM9
python tos.py monitor -p COM8
```

---

## COMMON CONFIGURATION FILE PATTERNS

### Pattern 1: Direct in Code (app_chat_bot.c)
```c
#define TUYA_DEVICE_UUID    "uuid8c8f65d1f1e8"
#define TUYA_DEVICE_AUTHKEY "bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn"
#define TUYA_PRODUCT_KEY    "swdqse2rvubela4c"
```

### Pattern 2: Separate Config File
```c
// tuya_config.h or config.h
#ifndef __TUYA_CONFIG_H__
#define __TUYA_CONFIG_H__

#define TUYA_DEVICE_UUID    "uuid8c8f65d1f1e8"
#define TUYA_DEVICE_AUTHKEY "bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn"
#define TUYA_PRODUCT_KEY    "swdqse2rvubela4c"

#define WIFI_SSID           "YourNetworkName"
#define WIFI_PASSWORD       "YourPassword"

#endif
```

### Pattern 3: YAML Configuration
```yaml
# project.yaml or tuya_config.yaml
device:
  uuid: uuid8c8f65d1f1e8
  authkey: bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn
  pid: swdqse2rvubela4c

wifi:
  ssid: YourNetworkName
  password: YourPassword

board: TUYA_T5AI_BOARD
```

---

## SEARCH COMMANDS TO FIND CONFIGURATION

Use these PowerShell commands to find where to update credentials:

```powershell
# Find UUID references
Get-ChildItem -Recurse -Include *.c,*.h | Select-String "uuid" -CaseSensitive

# Find WiFi config
Get-ChildItem -Recurse -Include *.c,*.h | Select-String "WIFI_SSID|ssid"

# Find device registration
Get-ChildItem -Recurse -Include *.c,*.h | Select-String "TUYA_DEVICE|PRODUCT_ID"

# Find config files
Get-ChildItem -Recurse -Include *config*.h,*config*.c,*.yaml

# Find CMakeLists for board config
Get-ChildItem -Recurse -Include CMakeLists.txt
```

---

## VERIFICATION CHECKLIST

Before building, verify:
- [ ] UUID = `uuid8c8f65d1f1e8`
- [ ] AuthKey = `bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn`
- [ ] PID = `swdqse2rvubela4c`
- [ ] WiFi SSID updated with your network
- [ ] WiFi Password updated
- [ ] Board set to `TUYA_T5AI_BOARD`
- [ ] Display enabled: `CONFIG_ENABLE_CHAT_DISPLAY=y`
- [ ] Language set to English (`media_src_en.h`)
- [ ] All 4 measurement files created
- [ ] All 3 existing files modified
- [ ] Old clipboard_manager files deleted (if present)

---

## TROUBLESHOOTING

### Build Fails - Credentials Not Found
**Issue**: Linker errors about undefined credentials
**Solution**: Update device credentials in configuration file

### WiFi Won't Connect
**Issue**: Device boots but won't connect to network
**Solution**: Verify SSID and password in WiFi config

### Wrong COM Port
**Issue**: Flash/monitor fails
**Solution**: Verify COM9 for flash, COM8 for monitor in Device Manager

### Display Not Working
**Issue**: Screen stays blank
**Solution**: Verify board config includes ILI9488 LCD driver

---

## EXAMPLE: TYPICAL app_chat_bot.c CREDENTIAL SECTION

Look for a section like this in `app_chat_bot.c`:

```c
/***********************************************************
***********************Device Config***********************
***********************************************************/

// UPDATE THESE VALUES
#define TUYA_DEVICE_UUID        "uuid8c8f65d1f1e8"
#define TUYA_DEVICE_AUTHKEY     "bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn"
#define TUYA_PRODUCT_ID         "swdqse2rvubela4c"

// UPDATE WIFI INFO
#define WIFI_SSID               "YOUR_NETWORK_NAME"
#define WIFI_PASSWORD           "YOUR_NETWORK_PASSWORD"
```

---

## BUTTON CONFIGURATION (T5 AI Board)

The board has buttons for different functions:

- **SW2 (Long Press)**: Network reset / Re-pairing mode
- **SW3**: Record/Stop voice input
- **SW4**: System actions

These are configured in the project - no changes needed unless you want to modify button behavior.

---

## TUYA IOT PLATFORM SETUP

The device will communicate with Tuya's cloud:

1. **Device should auto-register** using the UUID/AuthKey
2. **Monitor logs** via COM8 to see connection status
3. **Check Tuya IoT platform** at https://iot.tuya.com to verify device online
4. **PID links device** to your product configuration in Tuya cloud

---

## QUICK REFERENCE CARD

| Item | Value |
|------|-------|
| **UUID** | uuid8c8f65d1f1e8 |
| **AuthKey** | bLa2dXVt4x0u4Q8q9eScijNWHHvFRgQn |
| **PID** | swdqse2rvubela4c |
| **Flash Port** | COM9 |
| **Monitor Port** | COM8 |
| **Board** | TUYA_T5AI_BOARD |
| **Display** | ILI9488 (320x480) |
| **Language** | English (media_src_en.h) |

---

END OF HARDWARE SETUP GUIDE

Print this page and keep it handy during setup!
