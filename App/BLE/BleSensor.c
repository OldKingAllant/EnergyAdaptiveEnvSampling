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

#define CHECK_OR_RETURN(stm) if(BLE_STATUS_SUCCESS != (stm)) return FALSE;

#define ROLE_PERIPHERAL 0x1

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


BOOL BleSensor_Init() {
    if(BLE_STATUS_SUCCESS != BlueNRG_Stack_Initialization(&BLE_STACK_INIT)) {
        return FALSE;
    }

    CHECK_OR_RETURN(aci_hal_set_tx_power_level(TRUE, 0x7));
    CHECK_OR_RETURN(aci_gatt_init());
    CHECK_OR_RETURN(aci_gap_init(ROLE_PERIPHERAL, FALSE, sizeof(SENSOR_NAME), &g_ble_data.service_handle, &g_ble_data.device_name_char_handle, &g_ble_data.appearance_char_handle));
    CHECK_OR_RETURN(aci_gatt_update_char_value(g_ble_data.service_handle, g_ble_data.device_name_char_handle, 0, sizeof(SENSOR_NAME), (uint8_t*)SENSOR_NAME));
    CHECK_OR_RETURN(aci_gap_set_authentication_requirement(FALSE, FALSE, FALSE, FALSE, 7, 16, FALSE, 123456, FALSE));

    if(TRUE != BleSensor_RegisterEnvSensingService()) {
        return FALSE;
    }

    return BleSensor_SetConnectable();
}

BOOL BleSensor_RegisterEnvSensingService() {
    Service_UUID_t temp_service_uuid;
    Char_UUID_t temp_char_uuid;

    memcpy(temp_service_uuid.Service_UUID_128, ENV_SERVICE_UUID, sizeof(ENV_SERVICE_UUID));
    CHECK_OR_RETURN(aci_gatt_add_service(0x02, &temp_service_uuid, 0x01, 0x6, &g_ble_data.env_sensing.service_handle));

    memcpy(temp_char_uuid.Char_UUID_128, TEMP_CHAR_UUID, sizeof(TEMP_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.env_sensing.service_handle, 0x2, &temp_char_uuid, sizeof(int16_t), 0x2, FALSE, 0x4, 16, FALSE, &g_ble_data.env_sensing.temp_handle));

    memcpy(temp_char_uuid.Char_UUID_128, HUM_CHAR_UUID, sizeof(HUM_CHAR_UUID));
    CHECK_OR_RETURN(aci_gatt_add_char(g_ble_data.env_sensing.service_handle, 0x2, &temp_char_uuid, sizeof(int16_t), 0x2, FALSE, 0x4, 16, FALSE, &g_ble_data.env_sensing.hum_handle));

    return TRUE;
}

BOOL BleSensor_UpdateTemperature(int16_t _t) {
    return aci_gatt_update_char_value(g_ble_data.env_sensing.service_handle, g_ble_data.env_sensing.temp_handle, 0, sizeof(int16_t), (uint8_t*)&_t);
}

BOOL BleSensor_UpdateHumidity(uint16_t _h) {
    return aci_gatt_update_char_value(g_ble_data.env_sensing.service_handle, g_ble_data.env_sensing.hum_handle, 0, sizeof(uint16_t), (uint8_t*)&_h);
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

    COM_Printf("Disconnected: {Status=%.2X, Reason=%.2X}\n", Status, Reason);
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

    CHECK_OR_RETURN(aci_gap_set_discoverable(0x00, 160, 160, 0x00, 0x00, sizeof(SENSOR_NAME), (uint8_t*)SENSOR_NAME, 0, NULL, 0, 0));

    return aci_gap_update_adv_data(sizeof(ADV_DATA), ADV_DATA);
}

BOOL BleSensor_IsConnected() {
    return g_ble_data.conn.connected;
}