#ifndef WATER_CTRL_H
#define WATER_CTRL_H

#include <stdint.h>

typedef enum { PUMP_MODE_AUTO = 0, PUMP_MODE_ON, PUMP_MODE_OFF } PumpMode_t;

typedef enum {
    FAULT_NONE = 0,
    FAULT_COMM,        /* Modbus sensors not answering (latched)           */
    FAULT_DRY_RUN,     /* pump ON but no flow (latched)                    */
    FAULT_OVERFLOW     /* tank above overflow level (latched)              */
} Fault_t;

typedef struct {
    uint16_t   level_mm;
    uint8_t    level_pct;
    uint16_t   flow_deci_lpm;    /* flow in 0.1 L/min                       */
    uint32_t   total_l;          /* total litres reported by flow sensor    */
    uint8_t    pump_on;
    PumpMode_t mode;
    Fault_t    fault;            /* latched fault, cleared by Water_ResetFault() */
    uint8_t    leak_warning;     /* flow while pump OFF (not latched)       */
    uint8_t    sensors_ok;       /* last poll succeeded                     */
} WaterStatus_t;

void                 Water_Init(void);
void                 Water_Task(void);              /* call from main loop      */
void                 Water_SetMode(PumpMode_t m);
void                 Water_ResetFault(void);
const WaterStatus_t *Water_GetStatus(void);
const char          *Water_ModeName(PumpMode_t m);
const char          *Water_FaultName(Fault_t f);

#endif /* WATER_CTRL_H */
