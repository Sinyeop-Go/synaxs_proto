/**
 * @file pid.h
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief
 * @version 0.1
 * @date 2026-04-16
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef PID_H
#define PID_H
 /*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#ifdef __cplusplus
extern "C" {
#endif
/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
typedef struct {
    float kp;
    float ki;
    float kd;
    float dt;
    float integral;
    float prev_error;
    float output_limit;
} PID_Controller_t;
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
 * @param pid
 * @param kp
 * @param ki
 * @param kd
 * @param ts
 * @param limit
 */
void PID_Init(PID_Controller_t* pid, float kp, float ki, float kd, float ts, float limit);

/**
 * @brief
 *
 * @param pid
 */
void PID_Reset(PID_Controller_t* pid);

/**
 * @brief
 *
 * @param pid
 * @param target
 * @param feedback
 * @return float
 */
float PID_Step(PID_Controller_t* pid, float target, float feedback);

/**
 * @brief
 *
 * @param pid
 * @param kp
 * @param ki
 * @param kd
 */
void PID_SetGains(PID_Controller_t* pid, float kp, float ki, float kd);

#ifdef __cplusplus
}
#endif
#endif  // PID_H

/**< end of file */