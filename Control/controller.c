/**
 * @file controller.c
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief
 * @version 0.1
 * @date 2026-03-16
 *
 * @copyright Copyright (c) 2026
 *
 */
/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
#include "controller.h"

#include <stddef.h>

#include "drivers.h"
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
void Ctrl_Init(Controller_t* ctrl, float ts) {
    if (ctrl == NULL) return;

    ctrl->state = CTRL_IDLE;
    ctrl->mode = MODE_SPEED; // Default mode
    ctrl->target_torque = 0.0f;
    ctrl->target_speed = 0.0f;
    ctrl->target_position = 0.0f;
    ctrl->target_id = 0.0f;
    ctrl->target_iq = 0.0f;
    ctrl->pole_pairs = 2.0f; // PP=2 (4 poles)
    ctrl->kt = 0.03f;         // Default Kt = 0.03 Nm/A

    // Initialize PID controllers
    // Currents: Kp=2.0, Ki=200.0, Kd=0.0
    PID_Init(&ctrl->pid_id, 2.0f, 200.0f, 0.0f, ts, 24.0f);
    PID_Init(&ctrl->pid_iq, 2.0f, 200.0f, 0.0f, ts, 24.0f);

    // Speed: Kp=0.05, Ki=1.0, Kd=0.0001
    PID_Init(&ctrl->pid_speed, 0.05f, 1.0f, 0.0001f, ts, 10.0f); // Max 10A iq_ref

    // Position: Kp=20.0, Ki=0.0, Kd=0.5
    PID_Init(&ctrl->pid_pos, 20.0f, 0.0f, 0.5f, ts, 50.0f); // Max 50 rad/s speed_ref
}

void Ctrl_SetTargetTorque(Controller_t* ctrl, float torque) {
    if (ctrl == NULL) return;
    ctrl->target_torque = torque;
}

void Ctrl_SetTargetSpeed(Controller_t* ctrl, float speed) {
    if (ctrl == NULL) return;
    ctrl->target_speed = speed;
}

void Ctrl_SetTargetPosition(Controller_t* ctrl, float pos) {
    if (ctrl == NULL) return;
    ctrl->target_position = pos;
}

void Ctrl_SetMode(Controller_t* ctrl, ControlMode_t mode) {
    if (ctrl == NULL) return;
    ctrl->mode = mode;
}

void Ctrl_SetState(Controller_t* ctrl, ControlState_t state) {
    if (ctrl == NULL) return;
    ctrl->state = state;

    if (state != CTRL_RUNNING) {
        gatedriver_enable(ctrl->p_gatedriver, false);
        PID_Reset(&ctrl->pid_id);
        PID_Reset(&ctrl->pid_iq);
        PID_Reset(&ctrl->pid_speed);
        PID_Reset(&ctrl->pid_pos);
    } else {
        gatedriver_enable(ctrl->p_gatedriver, true);
    }
}

void Ctrl_Update(Controller_t* ctrl) {
    if (ctrl == NULL || ctrl->state != CTRL_RUNNING) {
        return;
    }

    // 1. Read Feedback
    float pos, vel;
    encoder_get_data(ctrl->p_encoder, &pos, &vel);

    ABC_t currents;
    currents.a = current_get_value(&ctrl->p_current[0]);
    currents.b = current_get_value(&ctrl->p_current[1]);
    currents.c = current_get_value(&ctrl->p_current[2]);

    float vdc = vdc_get_value(ctrl->p_vdc);

    // 2. Cascaded Control Loop
    if (ctrl->mode == MODE_POSITION) {
        // Position -> Speed -> Current
        float speed_ref = PID_Step(&ctrl->pid_pos, ctrl->target_position, pos);
        ctrl->target_iq = PID_Step(&ctrl->pid_speed, speed_ref, vel);
    }
    else if (ctrl->mode == MODE_SPEED) {
        // Speed -> Torque -> Current
        float torque_ref = PID_Step(&ctrl->pid_speed, ctrl->target_speed, vel);
        ctrl->target_iq = (ctrl->kt > 0.0f) ? (torque_ref / ctrl->kt) : torque_ref;
    }
    else if (ctrl->mode == MODE_TORQUE) {
        // Current (Torque) Only
        // target_torque in Nm -> target_iq in A
        ctrl->target_iq = (ctrl->kt > 0.0f) ? (ctrl->target_torque / ctrl->kt) : ctrl->target_torque;
    }

    ctrl->target_id = 0.0f; // MTPA @ low speed

    // 3. FOC Transformations
    float theta_e = pos * ctrl->pole_pairs;

    // Forward Clark/Park
    AlphaBeta_t ab_curr = FOC_Clark(currents);
    DQ_t dq_curr = FOC_Park(ab_curr, theta_e);

    // 4. Current Loop (Inner)
    float vd_ref = PID_Step(&ctrl->pid_id, ctrl->target_id, dq_curr.d);
    float vq_ref = PID_Step(&ctrl->pid_iq, ctrl->target_iq, dq_curr.q);

    // 5. Inverse Transformations
    DQ_t dq_volt = {vd_ref, vq_ref};
    AlphaBeta_t ab_volt = FOC_InvPark(dq_volt, theta_e);

    // 6. SVPWM Output
    SVPWM_t pwm = FOC_SVPWM(ab_volt, vdc);

    // 7. Drive PWM
    gatedriver_set_pwm(ctrl->p_gatedriver, pwm.duty_u * vdc, pwm.duty_v * vdc, pwm.duty_w * vdc);
}

void Ctrl_UpdateParams(Controller_t* ctrl, float kp_s, float ki_s, float kd_s, float kp_c, float ki_c, float kd_c) {
    if (ctrl == NULL) return;

    PID_SetGains(&ctrl->pid_speed, kp_s, ki_s, kd_s);
    PID_SetGains(&ctrl->pid_id, kp_c, ki_c, kd_c);
    PID_SetGains(&ctrl->pid_iq, kp_c, ki_c, kd_c);
}

void Ctrl_UpdatePosParams(Controller_t* ctrl, float kp_p, float ki_p, float kd_p) {
    if (ctrl == NULL) return;
    PID_SetGains(&ctrl->pid_pos, kp_p, ki_p, kd_p);
}

void Ctrl_UpdateMotorParams(Controller_t* ctrl, float pole_pairs, float kt) {
    if (ctrl == NULL) return;
    ctrl->pole_pairs = pole_pairs;
    ctrl->kt = kt;
}

/**< end of file */