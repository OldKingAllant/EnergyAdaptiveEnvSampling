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
    BOOL connected;
    uint16_t handle;
    uint8_t peer_address[6];
} Connection;

typedef struct {
    uint16_t service_handle;
    uint16_t device_name_char_handle;
    uint16_t appearance_char_handle;
    EnvSensingService env_sensing;
    Connection conn;
} BleData;

BleData g_ble_data;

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

/* Maybe timestamp char UUID 937F0003-BD92-4EC1-A4C9-62B54EC43193 */
static const uint8_t TIMESTAMP_CHAR_UUID[16] = {
    0x93, 0x31, 0xC4, 0x4E, 0xB5, 0x62, 0xC9, 0xA4,
    0xC1, 0x4E, 0x92, 0xBD, 0x04, 0x00, 0x7F, 0x93,
};

BOOL BleSensor_RegisterEnvSensingService();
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
#define BLE_PROP_NOTIFY 0x10
#define BLE_SEC_PERMISSION_NONE 0
#define BLE_GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP 0x4
#define BLE_VALUE_LEN_FIXED 0
#define BLE_ADV_CONN_INDIRECT 0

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

    COM_Printf("Successfully registered services and chars: {Service handle=%#.04X, Temp. handle=%#.04X, Hum. handle=%#.04X}\n", g_ble_data.env_sensing.service_handle,
        g_ble_data.env_sensing.temp_handle, g_ble_data.env_sensing.hum_handle);

    return TRUE;
}

BOOL BleSensor_UpdateTemperature(int16_t _t) {
    return aci_gatt_update_char_value(g_ble_data.env_sensing.service_handle, g_ble_data.env_sensing.temp_handle, 0, sizeof(int16_t), (uint8_t*)&_t) == BLE_STATUS_SUCCESS;
}

BOOL BleSensor_UpdateHumidity(uint16_t _h) {
    return aci_gatt_update_char_value(g_ble_data.env_sensing.service_handle, g_ble_data.env_sensing.hum_handle, 0, sizeof(uint16_t), (uint8_t*)&_h) == BLE_STATUS_SUCCESS;
}

void hci_le_connection_complete_event (uint8_t Status, uint16_t Connection_Handle, uint8_t Role, 
uint8_t Peer_Address_Type, uint8_t Peer_Address[6], uint16_t Conn_Interval, uint16_t Conn_Latency, uint16_t Supervision_Timeout, uint8_t Master_Clock_Accuracy) {
    g_ble_data.conn.connected = TRUE;
    g_ble_data.conn.handle = Connection_Handle;
    memcpy(g_ble_data.conn.peer_address, Peer_Address, 0x6);
    aci_l2cap_connection_parameter_update_req(g_ble_data.conn.handle, 8, 17, 0, 400);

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

    CHECK_OR_RETURN(aci_gap_set_discoverable(BLE_ADV_CONN_INDIRECT, 160, 160, BLE_PUBLIC_ADDRESS, 0x00, sizeof(SENSOR_NAME), (uint8_t*)SENSOR_NAME, 0, NULL, 0, 0));

    CHECK_OR_RETURN(aci_gap_update_adv_data(sizeof(ADV_DATA), ADV_DATA));

    return TRUE;
}

BOOL BleSensor_IsConnected() {
    return g_ble_data.conn.connected;
}

void BleSensor_Tick() {
    BTLE_StackTick();
}