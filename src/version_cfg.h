#pragma once
#include "comm_cfg.h"

#define CHIP_TYPE                   TLSR_8258_512K

#define APP_RELEASE                 0x01
#define APP_BUILD                   0x04
#define STACK_RELEASE               0x30
#define STACK_BUILD                 0x01

#define MANUFACTURER_CODE_TELINK    0x1141
/* Image type per pvvx's numbering (pvvx.github.io "ID numbers of alternative firmware"): 0x02nn = TLSR825x,
   nn = hardware ID. pvvx assigned 70 to the ZG-205Z (pvvx/pvvx.github.io#48).
   Builds 1.1..1.3 used 63 (0x023F, now another device in pvvx's table), builds before 1.1 used 0x0205.
   A device on 0x023F moves over with the transition file bin/1141-023f-<ver>-ZG205Z-to-id70.zigbee (makefile). */
#define BOARD_ZG205Z                70
#define IMAGE_TYPE                  ((CHIP_TYPE << 8) | BOARD_ZG205Z)          // 0x0246
#define FILE_VERSION                ((APP_RELEASE << 24) | (APP_BUILD << 16) | (STACK_RELEASE << 8) | STACK_BUILD)

#define ZCL_BASIC_MFG_NAME          {7,'H','O','B','E','I','A','N'}
#define ZCL_BASIC_MODEL_ID          {9,'Z','G','-','2','0','5','Z','-','c'}
#define ZCL_BASIC_SW_BUILD_ID       {5,'1','.','4','.','0'}

#define IS_BOOT_LOADER_IMAGE        0
#define RESV_FOR_APP_RAM_CODE_SIZE  0
#define IMAGE_OFFSET                APP_IMAGE_ADDR
