/**
 * @file pid.c
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief
 * @version 0.1
 * @date 2026-04-16
 *
 * @copyright Copyright (c) 2026
 *
 */
/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "pid.h"
/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/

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
void PID_Init(PID_Controller_t* pid, float kp, float ki, float kd, float dt, float limit)
{
    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
    pid->dt = dt;
    pid->output_limit = limit;
    pid->integral = 0.0f;
    pid->prev_error = 0.0f;
}

void PID_Reset(PID_Controller_t* pid) {
    pid->integral = 0.0f;
    pid->prev_error = 0.0f;
}

float PID_Step(PID_Controller_t* pid, float target, float feedback)
{
    float error = target - feedback;

    // Proportional
    float p_out = pid->kp * error;

    // Integral
    pid->integral += pid->ki * pid->dt * error;

    // Anti-windup
    if (pid->integral > pid->output_limit) pid->integral = pid->output_limit;
    if (pid->integral < -pid->output_limit) pid->integral = -pid->output_limit;

    // Derivative
    float d_out = pid->kd * (error - pid->prev_error) / pid->dt;
    pid->prev_error = error;

    float output = p_out + pid->integral + d_out;

    // Output Limit
    if (output > pid->output_limit) output = pid->output_limit;
    if (output < -pid->output_limit) output = -pid->output_limit;

    return output;
}

void PID_SetGains(PID_Controller_t* pid, float kp, float ki, float kd)
{
    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
}

/**< end of file */