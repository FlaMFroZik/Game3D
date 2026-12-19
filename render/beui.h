/* beui.h — BEUI: Basic and Easy UI для Game3D.
 *
 * Модель:
 *   - Один тип IObject, один enum IType.
 *   - Объекты в куче, массив IObject **objects хранит указатели.
 *   - Дети Panel: OArgs[0] = IObject **children, OArgs[1] = int *count.
 *     Пользователь сам кладёт детей и обновляет count.
 *   - Координаты (x, y) и z относительные; при обходе накапливаются.
 *   - Panel — невидимый контейнер (как <div>).
 *   - Глубина обхода ограничена BEUI_MAX_DEPTH.
 *   - Рендер и hit-test — рекурсивный обход с накоплением смещений.
 *
 * Ввод — из window.h (win_pointer_pixels, win_mouse_clicked).
 * Рендер — через draw_rect/draw_text (реализует 2dui.c).
 */
#ifndef BEUI_H
#define BEUI_H

#include <stddef.h>
#include "render/window.h"

#define BEUI_MAX_DEPTH 256
extern int g_screen_w;
extern int g_screen_h;
extern float g_ui_scale;

struct Font;

void  beui_frame_begin(const struct Font *font, int width, int height);
void  beui_frame_end(void);
float beui_text_width(const char *text, int font_size);
float beui_text_height(int font_size);

/* ================= типы ================= */

typedef enum {
    BUTTON,
    LABEL,
    PANEL,
    TEXTFIELD,
} IType;

typedef struct {
    IType   type;
    char   *name;
    int     x, y, sx, sy;   /* относительно родителя */
    int     z;              /* относительно родителя */
    float   visible;        /* 0.0 — скрыт, 1.0 — виден */
    void  **OArgs;          /* аргументы, смысл зависит от type */
    int     args;           /* количество аргументов */
} IObject;

/* ================= глобальный список ================= */

IObject **objects(void);
int       object_count(void);

/* ================= фабрики ================= */

IObject *Button(int x, int y, int z, int sx, int sy,
                const char *text, int color);

IObject *Label(int x, int y, int z, int sx, int sy,
               const char *text, int color, int font_size);

/* Panel — невидимый контейнер. OArgs: [0] = children, [1] = count. */
IObject *Panel(int x, int y, int z, int sx, int sy);

IObject *TextField(int x, int y, int z, int sx, int sy,
                   const char *text, int color);

/* ================= доступ к детям Panel ================= */

IObject **panel_children(IObject *panel);
int      *panel_count_ptr(IObject *panel);

/* ================= аргументы OArgs ================= */

int         arg_int(IObject *o, int idx);
const char *arg_str(IObject *o, int idx);
void        arg_set_int(IObject *o, int idx, int v);

/* ================= рендер-заглушки (реализует 2dui.c) ================= */

void draw_rect(int x, int y, int w, int h, int color);
void draw_text(int x, int y, const char *text, int color, int font_size);

/* ================= рендер + hit-test ================= */

/* Рисует всё дерево и возвращает массив объектов под курсором (сверху вниз).
 * Вызывающий освобождает результат через free(). */
IObject **render_and_hit(int mx, int my, int *mouse_count);

/* ================= ввод из window.h ================= */

/* Обрабатывает ввод текущего кадра: берёт пиксели из win_pointer_pixels,
 * вызывает render_and_hit, проверяет win_mouse_clicked(0).
 * Возвращает объект, по которому кликнули (mouse[0], если это BUTTON/TEXTFIELD),
 * и отдаёт mouse наружу (вызывающий free(mouse)). */
IObject *beui_input(WinWindow *w, int *mouse_count, IObject ***mouse_out);

/* ================= освобождение ================= */

void object_remove(IObject *o);
void object_free(IObject *o);
void free_all(void);

#endif /* BEUI_H */
