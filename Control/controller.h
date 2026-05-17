/**
 * @file controller.h
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief
 * @version 0.1
 * @date 2026-04-16
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef CONTROLLER_H
#define CONTROLLER_H
/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "pid.h"
#include "foc.h"

#ifdef __cplusplus
extern "C" {
#endif
#include "current/current.h"
#include "encoder/encoder.h"
#include "gatedriver/gatedriver.h"
#include "vdc/vdc.h"
/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
typedef enum { CTRL_IDLE = 0, CTRL_RUNNING, CTRL_FAULT } ControlState_t;
typedef enum { MODE_TORQUE = 0, MODE_SPEED, MODE_POSITION } ControlMode_t;

typedef struct {
    // Controller Internal State
    PID_Controller_t pid_id;
    PID_Controller_t pid_iq;
    PID_Controller_t pid_speed;
    PID_Controller_t pid_pos;

    float target_torque;   // [Nm → A via Kt]
    float target_speed;    // [rad/s]
    float target_position; // [rad]

    float target_id;       // [A]
    float target_iq;       // [A]

    ControlState_t state;
    ControlMode_t  mode;
    float pole_pairs;
    float kt;              // [Nm/A] Torque constant

    // Driver Handles
    current_t*    p_current;
    encoder_t*    p_encoder;
    gatedriver_t* p_gatedriver;
    vdc_t*        p_vdc;
} Controller_t;
/*------------------------------------------------------------------------------
------
------    Macro
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Global variables(external)
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Global Functions
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Private Functions
------
------------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
------
------    Private variables
------
------------------------------------------------------------------------------*/
/**
 * @brief
 *
 * @param ctrl
 * @param ts
 */
void Ctrl_Init(Controller_t* ctrl, float ts);

/**
 * @brief
 *
 * @param ctrl
 */
void Ctrl_Update(Controller_t* ctrl);

/**
 * @brief
 *
 * @param ctrl
 * @param torque
 */
void Ctrl_SetTargetTorque(Controller_t* ctrl, float torque);

/**
 * @brief
 *
 * @param ctrl
 * @param speed
 */
void Ctrl_SetTargetSpeed(Controller_t* ctrl, float speed);

/**
 * @brief
 *
 * @param ctrl
 * @param pos
 */
void Ctrl_SetTargetPosition(Controller_t* ctrl, float pos);

/**
 * @brief
 *
 * @param ctrl
 * @param mode
 */
void Ctrl_SetMode(Controller_t* ctrl, ControlMode_t mode);

/**
 * @brief
 *
 * @param ctrl
 * @param state
 */
void Ctrl_SetState(Controller_t* ctrl, ControlState_t state);

/**
 * @brief
 *
 * @param ctrl
 * @param kp_s
 * @param ki_s
 * @param kd_s
 * @param kp_c
 * @param ki_c
 * @param kd_c
 */
void Ctrl_UpdateParams(Controller_t* ctrl, float kp_s, float ki_s, float kd_s, float kp_c, float ki_c, float kd_c);

/**
 * @brief
 *
 * @param ctrl
 * @param kp_p
 * @param ki_p
 * @param kd_p
 */
void Ctrl_UpdatePosParams(Controller_t* ctrl, float kp_p, float ki_p, float kd_p);

/**
 * @brief
 *
 * @param ctrl
 * @param pole_pairs
 * @param kt
 */
void Ctrl_UpdateMotorParams(Controller_t* ctrl, float pole_pairs, float kt);

#ifdef __cplusplus
}
#endif
#endif  // CONTROLLER_H
/**< end of file */