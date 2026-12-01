#pragma once
#include "comm_cfg.h"

#define CHIP_TYPE                   TLSR_8258_512K

#define APP_RELEASE                 0x01
#define APP_BUILD                   0x02
#define STACK_RELEASE               0x30
#define STACK_BUILD                 0x01

#define MANUFACTURER_CODE_TELINK    0x1141
/* Image type per pvvx's numbering (pvvx.github.io "ID numbers of alternative firmware"): 0x02nn = TLSR825x,
   nn = hardware ID. The ZG-205Z has no ID in that table; 63 is the next free one after 62 (MJWSD07MMC).
   (Builds before 1.1 used 0x0205, which is pvvx's HW ID 5, another device.) */
#define BOARD_ZG205Z                63
#define IMAGE_TYPE                  ((CHIP_TYPE << 8) | BOARD_ZG205Z)          // 0x023F
#define FILE_VERSION                ((APP_RELEASE << 24) | (APP_BUILD << 16) | (STACK_RELEASE << 8) | STACK_BUILD)

#define ZCL_BASIC_MFG_NAME          {7,'H','O','B','E','I','A','N'}
#define ZCL_BASIC_MODEL_ID          {9,'Z','G','-','2','0','5','Z','-','c'}
#define ZCL_BASIC_SW_BUILD_ID       {5,'1','.','1','.','0'}

#define IS_BOOT_LOADER_IMAGE        0
#define RESV_FOR_APP_RAM_CODE_SIZE  0
#define IMAGE_OFFSET                APP_IMAGE_ADDR
