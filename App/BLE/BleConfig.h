#ifndef BLE_CONFIG_H
#define BLE_CONFIG_H

#include "bluenrg_x_device.h"
#include "compiler.h"
#include "stack_user_cfg.h"
#include "bluenrg1_stack.h"
#include <stdint.h>

/* Flash security database size */
#define FLASH_SEC_DB_SIZE       (0x400)

/* Flash server database size */
#define FLASH_SERVER_DB_SIZE    (0x400)

NO_INIT_SECTION(uint32_t stacklib_flash_data[TOTAL_FLASH_BUFFER_SIZE(FLASH_SEC_DB_SIZE, FLASH_SERVER_DB_SIZE)>>2], ".noinit.stacklib_flash_data");
// Keeps persistent BLE data such as the address
NO_INIT_SECTION(uint8_t stacklib_stored_device_id_data[56], ".noinit.stacklib_stored_device_id_data");

/// Max connections
#define NUM_LINKS 1

/* Default number of GAP and GATT services */
#define DEFAULT_NUM_GATT_SERVICES   2
/* Default number of GAP and GATT attributes */
#define DEFAULT_NUM_GATT_ATTRIBUTES 9

/* Number of services requests from the sensor demo */
/// For now we do not consider a battery level service,
/// only temperature report
#define NUM_APP_GATT_SERVICES 1

/* Number of attributes requests from the sensor demo */
/// I think this means to global number of attributes
/// (sum for each service). For now only the temperature + humidity
/// and their value + descriptor, maybe I'll add a timestamp
#define NUM_APP_GATT_ATTRIBUTES 6

/* Number of GATT attributes needed for the sensor demo. */
#define NUM_GATT_ATTRIBUTES     (DEFAULT_NUM_GATT_ATTRIBUTES + NUM_APP_GATT_ATTRIBUTES)

/* Number of GATT services needed for the sensor demo. */
#define NUM_GATT_SERVICES       (DEFAULT_NUM_GATT_SERVICES + NUM_APP_GATT_SERVICES)

/* Application characteristics maximum lenght */
/// Consider default BLE MTU = 23 bytes, where 3 are reserved
/// for the header
#define _MAX_ATT_SIZE	(20)

/* Set supported max value for attribute size: it is the biggest attribute size enabled by the application. */
#define APP_MAX_ATT_SIZE _MAX_ATT_SIZE
/// Should be the sum of the size for each attribute
#define ATT_VALUE_ARRAY_SIZE    (467)

#define MAX_ATT_MTU             (DEFAULT_ATT_MTU) 

/* Set supported max value for attribute size: it is the biggest attribute size enabled by the application */
#define MAX_ATT_SIZE            (APP_MAX_ATT_SIZE)  

/* Set the minumum number of prepare write requests needed for a long write procedure for a characteristic with len > 20bytes: 
 * 
 * It returns 0 for characteristics with len <= 20bytes
 * 
 * NOTE: If prepare write requests are used for a characteristic (reliable write on multiple characteristics), then 
 * this value should be set to the number of prepare write needed by the application.
 * 
 *  [New parameter added on BLE stack v2.x] 
*/
#define PREPARE_WRITE_LIST_SIZE PREP_WRITE_X_ATT(MAX_ATT_SIZE)

/* Additional number of memory blocks  to be added to the minimum  */
#define OPT_MBLOCKS		(6) /* 6:  for reaching the max throughput: ~220kbps (same as BLE stack 1.x) */

/* Set the number of memory block for packet allocation */
#define MBLOCKS_COUNT           (MBLOCKS_CALC(PREPARE_WRITE_LIST_SIZE, MAX_ATT_MTU, NUM_LINKS) + OPT_MBLOCKS)

/* RAM reserved to manage all the data stack according the number of links,
 * number of services, number of attributes and attribute value length
 */
NO_INIT(uint32_t dyn_alloc_a[TOTAL_BUFFER_SIZE(NUM_LINKS,NUM_GATT_ATTRIBUTES,NUM_GATT_SERVICES,ATT_VALUE_ARRAY_SIZE,MBLOCKS_COUNT,CONTROLLER_DATA_LENGTH_EXTENSION_ENABLED)>>2]);

/* Maximum duration of the connection event */
#define MAX_CONN_EVENT_LENGTH 0xFFFFFFFF

/* Sleep clock accuracy */
#if (LS_SOURCE == LS_SOURCE_INTERNAL_RO)

/* Sleep clock accuracy in Slave mode */
#define SLAVE_SLEEP_CLOCK_ACCURACY 500

/* Sleep clock accuracy in Master mode */
#define MASTER_SLEEP_CLOCK_ACCURACY MASTER_SCA_500ppm

#else

/* Sleep clock accuracy in Slave mode */
#define SLAVE_SLEEP_CLOCK_ACCURACY 500

/* Sleep clock accuracy in Master mode */
#define MASTER_SLEEP_CLOCK_ACCURACY MASTER_SCA_500ppm

#endif

/* Low Speed Oscillator source */
#if (LS_SOURCE == LS_SOURCE_INTERNAL_RO)
#define LOW_SPEED_SOURCE  1 // Internal RO
#else
#define LOW_SPEED_SOURCE  0 // External 32 KHz
#endif

/* High Speed start up time */
#define HS_STARTUP_TIME 600 // 800 us

/* Radio Config Hot Table */
extern uint8_t hot_table_radio_config[];

/* Low level hardware configuration data for the device */
#define CONFIG_TABLE            \
{                               \
  (uint32_t*)hot_table_radio_config,          \
  MAX_CONN_EVENT_LENGTH,        \
  SLAVE_SLEEP_CLOCK_ACCURACY,   \
  MASTER_SLEEP_CLOCK_ACCURACY,  \
  LOW_SPEED_SOURCE,             \
  HS_STARTUP_TIME               \
}

static const BlueNRG_Stack_Initialization_t BLE_STACK_INIT = {
    .bleStartFlashAddress =  (uint8_t*)stacklib_flash_data,
    .secDbSize = FLASH_SEC_DB_SIZE,
    .serverDbSize = FLASH_SERVER_DB_SIZE,
    .stored_device_id_data_p = (uint8_t*)stacklib_stored_device_id_data,
    .bleStartRamAddress = (uint8_t*)dyn_alloc_a,
    .total_buffer_size = TOTAL_BUFFER_SIZE(NUM_LINKS,NUM_GATT_ATTRIBUTES,NUM_GATT_SERVICES,ATT_VALUE_ARRAY_SIZE,MBLOCKS_COUNT,CONTROLLER_DATA_LENGTH_EXTENSION_ENABLED),
    .numAttrRecord = NUM_GATT_ATTRIBUTES,
    .numAttrServ = NUM_GATT_SERVICES,
    .attrValueArrSize = ATT_VALUE_ARRAY_SIZE,
    .numOfLinks = NUM_LINKS,
    .extended_packet_length_enable = 0,
    .prWriteListSize = PREPARE_WRITE_LIST_SIZE,
    .mblockCount = MBLOCKS_COUNT,
    .attMtu = MAX_ATT_MTU,
    .hardware_config = CONFIG_TABLE
};

#endif