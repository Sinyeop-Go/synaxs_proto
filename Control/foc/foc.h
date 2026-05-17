/**
 * @file foc.h
 * @author Sinyeop-Go (tigergo98@gmail.com)
 * @brief
 * @version 0.1
 * @date 2026-04-16
 *
 * @copyright Copyright (c) 2026
 *
 */
#ifndef FOC_H
#define FOC_H

#ifdef __cplusplus
extern "C" {
#endif
/*------------------------------------------------------------------------------
------
------    Includes
------
------------------------------------------------------------------------------*/
typedef struct {
    float alpha;
    float beta;
} AlphaBeta_t;

typedef struct {
    float d;
    float q;
} DQ_t;

typedef struct {
    float a;
    float b;
    float c;
} ABC_t;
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
/**
 * @brief
 *
 * @param abc
 * @return AlphaBeta_t
 */
AlphaBeta_t FOC_Clark(ABC_t abc);

/**
 * @brief
 *
 * @param ab
 * @param theta
 * @return DQ_t
 */
DQ_t FOC_Park(AlphaBeta_t ab, float theta);

/**
 * @brief
 *
 * @param dq
 * @param theta
 * @return AlphaBeta_t
 */
AlphaBeta_t FOC_InvPark(DQ_t dq, float theta);

/**
 * @brief
 *
 * @param ab
 * @return ABC_t
 */
ABC_t FOC_InvClark(AlphaBeta_t ab);

typedef struct {
    float duty_u;  // 0.0 ~ 1.0
    float duty_v;
    float duty_w;
    int sector;
} SVPWM_t;

/**
 * @brief
 *
 * @param ab
 * @param vdc
 * @return SVPWM_t
 */
SVPWM_t FOC_SVPWM(AlphaBeta_t ab, float vdc);

#ifdef __cplusplus
}
#endif
#endif  // FOC_H

/**< end of file */