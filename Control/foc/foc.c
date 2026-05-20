/**
 * @file foc.c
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
#include "foc.h"

#include <math.h>
/*------------------------------------------------------------------------------
------
------    Defines and Types
------
------------------------------------------------------------------------------*/
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SQRT3_INV (0.57735026919f)  // 1/sqrt(3)
/*------------------------------------------------------------------------------
------
------    Macro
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
AlphaBeta_t FOC_Clark(ABC_t abc)
{
    AlphaBeta_t ab;
    // Magnitude Invariant Clark Transformation
    ab.alpha = abc.a;
    ab.beta = (abc.a + 2.0f * abc.b) * SQRT3_INV;
    return ab;
}

DQ_t FOC_Park(AlphaBeta_t ab, float theta)
{
    DQ_t dq;
    float cos_th = cosf(theta);
    float sin_th = sinf(theta);

    dq.d = ab.alpha * cos_th + ab.beta * sin_th;
    dq.q = -ab.alpha * sin_th + ab.beta * cos_th;
    return dq;
}

AlphaBeta_t FOC_InvPark(DQ_t dq, float theta)
{
    AlphaBeta_t ab;
    float cos_th = cosf(theta);
    float sin_th = sinf(theta);

    ab.alpha = dq.d * cos_th - dq.q * sin_th;
    ab.beta = dq.d * sin_th + dq.q * cos_th;
    return ab;
}

ABC_t FOC_InvClark(AlphaBeta_t ab)
{
    ABC_t abc;
    abc.a = ab.alpha;
    abc.b = -0.5f * ab.alpha + (0.86602540378f) * ab.beta;  // 0.866 = sqrt(3)/2
    abc.c = -0.5f * ab.alpha - (0.86602540378f) * ab.beta;
    return abc;
}

#define SQRT3 (1.73205080757f)

SVPWM_t FOC_SVPWM(AlphaBeta_t ab, float vdc)
{
    SVPWM_t pwm;
    if (vdc <= 0.01f) {
        pwm.duty_u = 0.5f; pwm.duty_v = 0.5f; pwm.duty_w = 0.5f;
        pwm.sector = 0;
        return pwm;
    }

    // 1. Inverse Clark to get Phase Voltages (V_an, V_bn, V_cn)
    ABC_t v_abc = FOC_InvClark(ab);

    // 2. Find Min and Max
    float v_max = v_abc.a;
    if (v_abc.b > v_max) v_max = v_abc.b;
    if (v_abc.c > v_max) v_max = v_abc.c;

    float v_min = v_abc.a;
    if (v_abc.b < v_min) v_min = v_abc.b;
    if (v_abc.c < v_min) v_min = v_abc.c;

    // 3. Compute Common-mode voltage (Mid-point shift)
    // V_cm = -(Vmax + Vmin) / 2
    float v_cm = -0.5f * (v_max + v_min);

    // 4. Assign Duties (Normalized to 0~1)
    // Duty = (V_phase + V_cm) / Vdc + 0.5
    pwm.duty_u = (v_abc.a + v_cm) / vdc + 0.5f;
    pwm.duty_v = (v_abc.b + v_cm) / vdc + 0.5f;
    pwm.duty_w = (v_abc.c + v_cm) / vdc + 0.5f;

    // Numerical clamp for safety
    if (pwm.duty_u > 1.0f) pwm.duty_u = 1.0f; else if (pwm.duty_u < 0.0f) pwm.duty_u = 0.0f;
    if (pwm.duty_v > 1.0f) pwm.duty_v = 1.0f; else if (pwm.duty_v < 0.0f) pwm.duty_v = 0.0f;
    if (pwm.duty_w > 1.0f) pwm.duty_w = 1.0f; else if (pwm.duty_w < 0.0f) pwm.duty_w = 0.0f;

    // Sector identification for telemetry (Approximate)
    float angle = atan2f(ab.beta, ab.alpha) * (180.0f / M_PI);
    if (angle < 0) angle += 360.0f;
    pwm.sector = (int)(angle / 60.0f) + 1;

    return pwm;
}
/**< end of file */