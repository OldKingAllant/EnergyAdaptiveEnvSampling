#include "BleSensor.h"
#include "BleConfig.h"
#include "Com.h"

#include "ble_status.h"
#include "bluenrg1_api.h"
#include "bluenrg1_stack.h"
#include "hal_types.h"

#include <stdint.h>
#include <string.h>

#define SENSOR_NAME_CHARS 'M', 'Y', '-', 'S', 'E', 'N', 'S', 'O', 'R'
char SENSOR_NAME[] = {SENSOR_NAME_CHARS};

#define CHECK_OR_RETURN(stm) { \
    tBleStatus status = (stm); \
    if(BLE_STATUS_SUCCESS != status) { \
    BleSensor_PrintStatus(__LINE__, status); \
    return FALSE; \
    } }

typedef struct {
    uint16_t service_handle;
    uint16_t temp_handle;
    uint16_t hum_handle;
    uint16_t timestamp_handle;
} EnvSensingService;

typedef struct {
    uint16_t service_handle;
    uint16_t battery_level_handle;
    uint16_t is_plugged_handle;
} BatteryService;

typedef struct {
    uint16_t service_handle;
    uint16_t enable_uart_handle;
    uint16_t disable_deep_sleep_handle;
} DebugService;

typedef struct {
    BOOL connected;
    uint16_t handle;
    uint8_t peer_address[6];
} Connection;

typedef struct {
    uint16_t service_handle;
    uint16_t device_name_char_handle;
    uint16_t appearance_char_handle;
    EnvSensingService env_sensing;
    BatteryService battery;
    DebugService debug;
    Connection conn;
} BleData;

BleData g_ble_data;

typedef struct {
    BOOL enable_uart;
    BOOL disable_deep_sleep;
} DebugConfig;

DebugConfig debug_config = { .enable_uart = TRUE, .disable_deep_sleep = FALSE };

/* Env. sensing UUID 937F0001-BD92-4EC1-A4C9-62B54EC43193 */
static const uint8_t ENV_SERVICE_UUID[16] = {
    0x93, 0x31, 0xC4, 0x4E, 0xB5, 0x62, 0xC9, 0xA4,
    0xC1, 0x4E, 0x92, 0xBD, 0x01, 0x00, 0x7F, 0x93,
};

/* Temperature char UUID 937F0002-BD92-4EC1-A4C9-62B54EC43193 */
static const uint8_t TEMP_CHAR_UUID[16] = {
    0x93, 0x31, 0xC4, 0x4E, 0xB5, 0x62, 0xC9, 0xA4,
    0xC1, 0x4E, 0x92, 0xBD, 0x02, 0x00, 0x7F, 0x93,
};

/* Humidity char UUID 937F0003-BD92-4EC1-A4C9-62B54EC43193 */
static const uint8_t HUM_CHAR_UUID[16] = {
    0x93, 0x31, 0xC4, 0x4E, 0xB5, 0x62, 0xC9, 0xA4,
    0xC1, 0x4E, 0x92, 0xBD, 0x03, 0x00, 0x7F, 0x93,
};

/* F7CD0001-950E-4A19-BCA6-2C0D7E95FC6F*/
static const uint8_t BATTERY_SERVICE_UUID[16] = {
    0x6F, 0xFC, 0x95, 0x7E, 0x0D, 0x2C, 0xA6, 0xBC,
    0x19, 0x4A, 0x0E, 0x95, 0x01, 0x00, 0xCD, 0xF7,
};

/* F7CD0002-950E-4A19-BCA6-2C0D7E95FC6F*/
static const uint8_t BATTTERY_PLUGGED_CHAR_UUID[16] = {
    0x6F, 0xFC, 0x95, 0x7E, 0x0D, 0x2C, 0xA6, 0xBC,
    0x19, 0x4A, 0x0E, 0x95, 0x02, 0x00, 0xCD, 0xF7,
};

/* F7CD0003-950E-4A19-BCA6-2C0D7E95FC6F*/
static const uint8_t BATTERY_LEVEL_CHAR_UUID[16] = {
    0x6F, 0xFC, 0x95, 0x7E, 0x0D, 0x2C, 0xA6, 0xBC,
    0x19, 0x4A, 0x0E, 0x95, 0x03, 0x00, 0xCD, 0xF7,
};

/* 90530001-D702-4D03-9D88-EF034CF1783A*/
static const uint8_t DEBUG_SERVICE_UUID[16] = {
    0x3A, 0x78, 0xF1, 0x4C, 0x03, 0xEF, 0x88, 0x9D,
    0x03, 0x4D, 0x02, 0xD7, 0x01, 0x00, 0x53, 0x90,
};

/* 90530002-D702-4D03-9D88-EF034CF1783A*/
static const uint8_t DEBUG_UART_ENABLE_CHAR_UUID[16] = {
    0x3A, 0x78, 0xF1, 0x4C, 0x03, 0xEF, 0x88, 0x9D,
    0x03, 0x4D, 0x02, 0xD7, 0x02, 0x00, 0x53, 0x90,
};

/* 90530003-D702-4D03-9D88-EF034CF1783A*/
static const uint8_t DEBUG_DISABLE_SLEEP_CHAR_UUID[16] = {
    0x3A, 0x78, 0xF1, 0x4C, 0x03, 0xEF, 0x88, 0x9D,
    0x03, 0x4D, 0x02, 0xD7, 0x03, 0x00, 0x53, 0x90,
};

BOOL BleSensor_RegisterEnvSensingService();
BOOL BleSensor_RegisterBatteryService();
BOOL BleSensor_RegisterDebugService();
BOOL BleSensor_SetConnectable();

#define BLE_ROLE_PERIPHERAL 0x1
#define BLE_SECURITY_DISABLED 0
#define BLE_NO_BONDING 0
#define BLE_MITM_NOT_REQUIRED 0
#define BLE_SC_NOT_SUPPORTED 0
#define BLE_KEY_NOT_SUPPORTED 0
#define BLE_PUBLIC_ADDRESS 0
#define BLE_UUID_TYPE_128 0x2
#define BLE_PRIMARY_SERVICE 0x1
#define BLE_PROP_READ 0x2
#define BLE_PROP_WRITE 0x8
#define BLE_PROP_NOTIFY 0x10
#define BLE_SEC_PERMISSION_NONE 0
#define BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP 0x4
#define BLE_GATT_NOTIFY_WRITE_REQ_AND_WAIT_FOR_APPL_RESP 0x2
#define BLE_VALUE_LEN_FIXED 0
#define BLE_ADV_CONN_INDIRECT 0
#define BLE_WRITE_OK 0
#define BLE_WRITE_ERROR 1

void BleSensor_PrintStatus(uint32_t _line, tBleStatus _status) {
    COM_Printf("BleSensor.c(line %ul): Stack returned ", _line);
    switch (_status) {
    case BLE_STATUS_INSUFFICIENT_RESOURCES:
        COM_Printf("INSUFFICIENT RESOURCES\n");
        break;
    case BLE_STATUS_OUT_OF_MEMORY:
        COM_Printf("OUT OF MEMORY\n");
        break;
    case BLE_STATUS_ERROR:
        COM_Printf("GENERIC ERROR (%#.02X)\n", _status);
        break;
    default:
        COM_Printf("UNKNOWN ERROR (%#.02X)\n", _status);
    }
}

BOOL BleSensor_Init() {
    if(BLE_STATUS_SUCCESS != BlueNRG_Stack_Initialization(&BLE_STACK_INIT)) {
        return FALSE;
    }

    CHECK_OR_RETURN(aci_hal_set_tx_power_level(TRUE, 0x7));
    CHECK_OR_RETURN(aci_gatt_init());
    CHECK_OR_RETURN(aci_gap_init(BLE_ROLE_PERIPHERAL, BLE_SECURITY_DISABLED, sizeof(SENSOR_NAME), &g_ble_data.service_handle, &g_ble_data.device_name_char_handle, &g_ble_data.appearance_char_handle));
    CHECK_OR_RETURN(aci_gatt_update_char_value(g_ble_data.service_handle, g_ble_data.device_name_char_handle, 0, sizeof(SENSOR_NAME), (uint8_t*)SENSOR_NAME));
    CHECK_OR_RETURN(aci_gap_set_authentication_requirement(BLE_NO_BONDING, BLE_MITM_NOT_REQUIRED, BLE_SC_NOT_SUPPORTED, BLE_KEY_NOT_SUPPORTED, 7, 16, FALSE, 123456, BLE_PUBLIC_ADDRESS));

    if(TRUE != BleSensor_RegisterEnvSensingService()) {
        return FALSE;
    }

    if(TRUE != BleSensor_RegisterBatteryService()) {
        return FALSE;
    }

    if(TRUE != BleSensor_RegisterDebugService()) {
        return FALSE;
    }

    COM_Printf("Initial debug config: {UART=%s, Deep sleep=%s}\n", debug_config.enable_uart ? "TRUE" : "FALSE", 
        debug_config.disable_deep_sleep ? "FALSE" : "TRUE");

    CHECK_OR_RETURN(aci_gatt_update_char_value(g_ble_data.debug.service_handle, g_ble_data.debug.enable_uart_handle, 0, sizeof(uint8_t), 
        (uint8_t*)&debug_config.enable_uart));
    CHECK_OR_RETURN(aci_gatt_update_char_value(g_ble_data.debug.service_handle, g_ble_data.debug.disable_deep_sleep_handle, 0, sizeof(uint8_t), 
        (uint8_t*)&debug_config.disable_deep_sleep));

    return BleSensor_SetConnectable();
}

BOOL BleSensor_RegisterEnvSensingService() {
    Service_UUID_t temp_service_uuid;
    Char_UUID_t temp_char_uuid;

    memcpy(temp_service_uuid.Service_UUID_128, ENV_SERVICE_UUID, sizeof(ENV_SERVICE_UUID));
    CHECK_OR_RETURN(aci_gatt_add_service(BLE_UUID_TYPE_128, &temp_service_uuid, BLE_PRIMARY_SERVICE, 0x9, &g_ble_data.env_sensing.service_handle));

    memcpy(temp_char_uuid.Char_UUID_128, TEMP_CHAR_UUID, sizeof(TEMP_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.env_sensing.service_handle, BLE_UUID_TYPE_128, &temp_char_uuid, sizeof(int16_t), BLE_PROP_READ | BLE_PROP_NOTIFY, BLE_SEC_PERMISSION_NONE,
        BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP, 16, BLE_VALUE_LEN_FIXED, &g_ble_data.env_sensing.temp_handle));

    memcpy(temp_char_uuid.Char_UUID_128, HUM_CHAR_UUID, sizeof(HUM_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.env_sensing.service_handle, BLE_UUID_TYPE_128, &temp_char_uuid, sizeof(int16_t), BLE_PROP_READ | BLE_PROP_NOTIFY, BLE_SEC_PERMISSION_NONE, 
        BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP, 16, BLE_VALUE_LEN_FIXED, &g_ble_data.env_sensing.hum_handle));

    COM_Printf("Successfully registered env. sensing services and chars: {Service handle=%#.04X, Temp. handle=%#.04X, Hum. handle=%#.04X}\n", g_ble_data.env_sensing.service_handle,
        g_ble_data.env_sensing.temp_handle, g_ble_data.env_sensing.hum_handle);

    return TRUE;
}

BOOL BleSensor_RegisterBatteryService() {
    Service_UUID_t temp_service_uuid;
    Char_UUID_t temp_char_uuid;

    memcpy(temp_service_uuid.Service_UUID_128, BATTERY_SERVICE_UUID, sizeof(BATTERY_SERVICE_UUID));
    CHECK_OR_RETURN(aci_gatt_add_service(BLE_UUID_TYPE_128, &temp_service_uuid, BLE_PRIMARY_SERVICE, 0x9, &g_ble_data.battery.service_handle));

    memcpy(temp_char_uuid.Char_UUID_128, BATTTERY_PLUGGED_CHAR_UUID, sizeof(BATTTERY_PLUGGED_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.battery.service_handle, BLE_UUID_TYPE_128, &temp_char_uuid, sizeof(uint8_t), BLE_PROP_READ | BLE_PROP_NOTIFY, BLE_SEC_PERMISSION_NONE,
        BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP, 16, BLE_VALUE_LEN_FIXED, &g_ble_data.battery.is_plugged_handle));

    memcpy(temp_char_uuid.Char_UUID_128, BATTERY_LEVEL_CHAR_UUID, sizeof(BATTERY_LEVEL_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.battery.service_handle, BLE_UUID_TYPE_128, &temp_char_uuid, sizeof(uint16_t), BLE_PROP_READ | BLE_PROP_NOTIFY, BLE_SEC_PERMISSION_NONE, 
        BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP, 16, BLE_VALUE_LEN_FIXED, &g_ble_data.battery.battery_level_handle));

    COM_Printf("Successfully registered battery service and chars: {Service handle=%#.04X, is_plugged handle=%#.04X, Battery level handle=%#.04X}\n", g_ble_data.battery.service_handle,
        g_ble_data.battery.is_plugged_handle, g_ble_data.battery.battery_level_handle);

    return TRUE;
}

BOOL BleSensor_RegisterDebugService() {
    Service_UUID_t temp_service_uuid;
    Char_UUID_t temp_char_uuid;

    memcpy(temp_service_uuid.Service_UUID_128, DEBUG_SERVICE_UUID, sizeof(DEBUG_SERVICE_UUID));
    CHECK_OR_RETURN(aci_gatt_add_service(BLE_UUID_TYPE_128, &temp_service_uuid, BLE_PRIMARY_SERVICE, 0x6, &g_ble_data.debug.service_handle));

    memcpy(temp_char_uuid.Char_UUID_128, DEBUG_UART_ENABLE_CHAR_UUID, sizeof(DEBUG_UART_ENABLE_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.debug.service_handle, BLE_UUID_TYPE_128, &temp_char_uuid, sizeof(uint8_t), BLE_PROP_READ | BLE_PROP_WRITE, BLE_SEC_PERMISSION_NONE,
        BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP | BLE_GATT_NOTIFY_WRITE_REQ_AND_WAIT_FOR_APPL_RESP, 16, BLE_VALUE_LEN_FIXED, &g_ble_data.debug.enable_uart_handle));

    memcpy(temp_char_uuid.Char_UUID_128, DEBUG_DISABLE_SLEEP_CHAR_UUID, sizeof(DEBUG_DISABLE_SLEEP_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.debug.service_handle, BLE_UUID_TYPE_128, &temp_char_uuid, sizeof(uint8_t), BLE_PROP_READ | BLE_PROP_WRITE, BLE_SEC_PERMISSION_NONE,
        BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP | BLE_GATT_NOTIFY_WRITE_REQ_AND_WAIT_FOR_APPL_RESP, 16, BLE_VALUE_LEN_FIXED, &g_ble_data.debug.disable_deep_sleep_handle));

    COM_Printf("Successfully registered debug service and chars: {Service handle=%#.04X, UART enable handle=%#.04X, Deep sleep disable handle=%#.04X}\n", g_ble_data.debug.service_handle,
        g_ble_data.debug.enable_uart_handle, g_ble_data.debug.disable_deep_sleep_handle);

    return TRUE;
}

BOOL BleSensor_UpdateTemperature(int16_t _t) {
    return aci_gatt_update_char_value(g_ble_data.env_sensing.service_handle, g_ble_data.env_sensing.temp_handle, 0, sizeof(int16_t), (uint8_t*)&_t) == BLE_STATUS_SUCCESS;
}

BOOL BleSensor_UpdateHumidity(uint16_t _h) {
    return aci_gatt_update_char_value(g_ble_data.env_sensing.service_handle, g_ble_data.env_sensing.hum_handle, 0, sizeof(uint16_t), (uint8_t*)&_h) == BLE_STATUS_SUCCESS;
}

BOOL BleSensor_UpdateBatteryLevel(uint16_t _level) {
    return aci_gatt_update_char_value(g_ble_data.battery.service_handle, g_ble_data.battery.battery_level_handle, 
        0, sizeof(uint16_t), (uint8_t*)&_level) == BLE_STATUS_SUCCESS;
}

BOOL BleSensor_UpdateIsPlugged(BOOL _is_plugged) {
    return aci_gatt_update_char_value(g_ble_data.battery.service_handle, g_ble_data.battery.is_plugged_handle,
        0, sizeof(BOOL), (uint8_t*)&_is_plugged) == BLE_STATUS_SUCCESS;
}

void hci_le_connection_complete_event (uint8_t Status, uint16_t Connection_Handle, uint8_t Role, 
uint8_t Peer_Address_Type, uint8_t Peer_Address[6], uint16_t Conn_Interval, uint16_t Conn_Latency, uint16_t Supervision_Timeout, uint8_t Master_Clock_Accuracy) {
    g_ble_data.conn.connected = TRUE;
    g_ble_data.conn.handle = Connection_Handle;
    memcpy(g_ble_data.conn.peer_address, Peer_Address, 0x6);
    aci_l2cap_connection_parameter_update_req(g_ble_data.conn.handle, 0x18, 0x28, 0x4, 500);

    COM_Printf("Connected: {Handle=%d, Peer address=%.2X.%.2X.%.2X.%.2X.%.2X.%.2X}\n", Connection_Handle, 
        Peer_Address[0], Peer_Address[1], Peer_Address[2], Peer_Address[3], Peer_Address[4], Peer_Address[5]);
}

void hci_disconnection_complete_event(uint8_t Status, uint16_t Connection_Handle, uint8_t Reason) {
    g_ble_data.conn.connected = FALSE;
    g_ble_data.conn.handle = 0;

    COM_Printf("Disconnected: {Status=%#.2X, Reason=%#.2X}\n", Status, Reason);
}

void aci_gatt_read_permit_req_event(uint16_t Connection_Handle, uint16_t Attribute_Handle, uint16_t Offset) {
    COM_Printf("Connection %#.04X, reading attribute %#.04X, offset %#.04X\n", Connection_Handle, Attribute_Handle, Offset);
    aci_gatt_allow_read(Connection_Handle);
}

void aci_gatt_write_permit_req_event (uint16_t Connection_Handle, uint16_t Attribute_Handle, uint8_t Data_Length, uint8_t Data[]) {
    COM_Printf("Connection %#.04X, write request on attribute %#.04X\n", Connection_Handle, Attribute_Handle);
    if (Attribute_Handle == (g_ble_data.debug.enable_uart_handle + 1) && Data_Length == sizeof(uint8_t)) {
        COM_Printf("UART enabled: %s\n", Data[0] ? "TRUE" : "FALSE");
        debug_config.enable_uart = (BOOL)Data[0];
    }
    else if(Attribute_Handle == (g_ble_data.debug.disable_deep_sleep_handle + 1) && Data_Length == sizeof(uint8_t)) {
        COM_Printf("Disable deep sleep: %s\n", Data[0] ? "TRUE" : "FALSE");
        debug_config.disable_deep_sleep = (BOOL)Data[0];
    }
    else {
        aci_gatt_write_resp(Connection_Handle, Attribute_Handle, BLE_WRITE_ERROR, 0xFC, Data_Length, Data);
        COM_Printf("WRITE ERROR: attribute is invalid or invalid length (%d)\n", Data_Length);
        COM_Printf("Expected length = 1 and handle %#.04X or %#.04X\n", g_ble_data.debug.enable_uart_handle + 1, 
            g_ble_data.debug.disable_deep_sleep_handle);
        return;
    }
    aci_gatt_write_resp(Connection_Handle, Attribute_Handle, BLE_WRITE_OK, 0, Data_Length, Data);
}

void aci_l2cap_connection_update_resp_event(uint16_t Connection_Handle, uint16_t Result) {
    COM_Printf("Connection parameters update response: {result=%#.04X}\n", Result);
}		

void aci_l2cap_command_reject_event(uint16_t Connection_Handle, uint8_t Identifier, uint16_t Reason, uint8_t Data_Length, uint8_t Data[]) {
    COM_Printf("CONNECTION UPDATE REQUEST FAILED: {reason=%#.04X}\n", Reason);
}

BOOL BleSensor_SetConnectable() {
    uint8_t ADV_DATA[] = {
        0x2, 0xA, 0x0,
        sizeof(SENSOR_NAME) + 0x1, 0x9, SENSOR_NAME_CHARS
    };

    uint8_t sizeBDAddr;
	uint8_t randBDAddr[6];

	CHECK_OR_RETURN(aci_hal_read_config_data(0x80, &sizeBDAddr, randBDAddr));

    CHECK_OR_RETURN(aci_hal_set_tx_power_level(1, 0x04));
    CHECK_OR_RETURN(hci_le_set_scan_response_data(0x0, NULL));

    CHECK_OR_RETURN(aci_gap_set_discoverable(BLE_ADV_CONN_INDIRECT, 400, 400, BLE_PUBLIC_ADDRESS, 0x00, sizeof(SENSOR_NAME), (uint8_t*)SENSOR_NAME, 0, NULL, 0, 0));

    CHECK_OR_RETURN(aci_gap_update_adv_data(sizeof(ADV_DATA), ADV_DATA));

    return TRUE;
}

BOOL BleSensor_IsConnected() {
    return g_ble_data.conn.connected;
}

BOOL BleSensor_GetUartEnable() {
    return debug_config.enable_uart;
}

BOOL BleSensor_GetDeepSleepDisable() {
    return debug_config.disable_deep_sleep;
}

void BleSensor_Tick() {
    BTLE_StackTick();
}