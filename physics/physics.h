#ifndef PHYSICS_H
#define PHYSICS_H

/* ------------------------------------------------------------------
 * Физика игрока и общая частота тиков клиента (TPS / PTT).
 * Модуль ничего не знает про GLFW и OpenGL: на вход идёт PlayerInput,
 * на выходе — обновлённое состояние игрока (Player).
 * ------------------------------------------------------------------ */

#define CLIENT_DEFAULT_TPS 60.0    /* базовая частота тиков без сети, тиков/с */
#define CLIENT_DEFAULT_PTT (1000.0 / CLIENT_DEFAULT_TPS)
#define CLIENT_MIN_PTT_MS  1.0     /* нижняя граница PTT (<= 1000 TPS) */
#define CLIENT_MAX_PTT_MS  200.0   /* верхняя граница PTT (>= 5 TPS для устойчивости физики) */

#define PHYS_MOVE_SPEED  8.0f   /* скорость ходьбы, мировых единиц в секунду */
#define PHYS_RUN_FACTOR  2.0f   /* во сколько раз бег быстрее ходьбы (Shift) */
/* Чувствительность обзора мышью: радиан поворота на пиксель смещения.
 * Обзор событийный (сколько мышь сдвинулась — на столько и повернулись),
 * поэтому от частоты кадров и шага физики он не зависит. */
#define PHYS_MOUSE_SENSITIVITY 0.0028f
#define PHYS_GRAVITY    -9.8f   /* ускорение свободного падения */
#define PHYS_JUMP_FORCE  6.0f   /* начальная скорость прыжка */
#define PHYS_PITCH_LIMIT 1.5f   /* куда можно задирать/опускать взгляд */

#define PHYS_START_Y     20.0f  /* стартовая высота камеры */
#define PHYS_START_PITCH (-0.5f)

typedef struct {
    float x, y, z;   /* позиция камеры (центр коллайдера) */
    float yaw;       /* поворот влево/вправо, радианы */
    float pitch;     /* наклон вверх/вниз, радианы */
    float vel_y;     /* вертикальная скорость */
} Player;

/* Намерения игрока на текущий шаг; значения осей в [-1 .. 1]. */
typedef struct {
    float forward;   /* -1 назад, +1 вперёд */
    float strafe;    /* -1 влево, +1 вправо */
    int   jump;      /* пробел */
    int   run;       /* shift — ускорение */
} PlayerInput;

/* Сброс и пересчёт общего TPS клиента на тике по формуле TPS = 1000 / PTT. */
void client_tick_reset(void);
double client_tick_update(double ptt_ms);
double client_tps(void);
double client_ptt_ms(void);
double client_tick_step(void);

void phys_init(Player *p);

/* Один шаг физики с текущим dt = 1 / TPS (в секундах). */
void phys_update(Player *p, const PlayerInput *in, double dt);

/* Поворот камеры на приращение углов (радианы): +d_yaw — вправо,
 * +d_pitch — вверх. Наклон ограничен PHYS_PITCH_LIMIT. */
void phys_look(Player *p, float d_yaw, float d_pitch);

/* Единичный вектор взгляда камеры. */
void phys_view_dir(const Player *p, float *dx, float *dy, float *dz);

#endif
