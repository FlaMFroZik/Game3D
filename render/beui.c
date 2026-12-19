/* beui.c — реализация BEUI. Общается с window.h, не вызывает GLFW напрямую. */
#include "beui.h"
#include "render/window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ================= глобальный список ================= */

static IObject **g_objects = NULL;
static int       g_object_count = 0;
static int       g_object_cap = 0;

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if(!p){ fprintf(stderr, "beui: нет памяти\n"); exit(1); }
    return p;
}

static void *xcalloc(size_t n, size_t s)
{
    void *p = calloc(n, s);
    if(!p){ fprintf(stderr, "beui: нет памяти\n"); exit(1); }
    return p;
}

static char *xstrdup(const char *s)
{
    if(!s) s = "";
    const size_t n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}
#define strdup xstrdup

IObject **objects(void)      { return g_objects; }
int       object_count(void) { return g_object_count; }

static IObject *object_new(void)
{
    IObject *o = xcalloc(1, sizeof(IObject));
    if(g_object_count == g_object_cap){
        g_object_cap = g_object_cap ? g_object_cap * 2 : 16;
        g_objects = realloc(g_objects, (size_t)g_object_cap * sizeof(IObject *));
        if(!g_objects){ fprintf(stderr, "beui: нет памяти\n"); exit(1); }
    }
    g_objects[g_object_count++] = o;
    return o;
}

void object_free(IObject *o)
{
    if(!o) return;
    free(o->name);
    if(o->OArgs){
        for(int i = 0; i < o->args; i++) free(o->OArgs[i]);
        free(o->OArgs);
    }
    free(o);
}

void free_all(void)
{
    for(int i = 0; i < g_object_count; i++) object_free(g_objects[i]);
    free(g_objects);
    g_objects = NULL;
    g_object_count = g_object_cap = 0;
}

/* ================= OArgs ================= */

int arg_int(IObject *o, int idx)
{
    return *(int *)o->OArgs[idx];
}

const char *arg_str(IObject *o, int idx)
{
    return (const char *)o->OArgs[idx];
}

void arg_set_int(IObject *o, int idx, int v)
{
    o->OArgs[idx] = xmalloc(sizeof(int));
    *(int *)o->OArgs[idx] = v;
}

/* ================= фабрики ================= */

IObject *Button(int x, int y, int z, int sx, int sy,
                const char *text, int color)
{
    IObject *o = object_new();
    o->type  = BUTTON;
    o->name  = strdup(text ? text : "");
    o->x = x; o->y = y; o->z = z;
    o->sx = sx; o->sy = sy;
    o->visible = 1.0f;

    o->args = 2;
    o->OArgs = xcalloc((size_t)o->args, sizeof(void *));
    o->OArgs[0] = strdup(text ? text : "");
    arg_set_int(o, 1, color);
    return o;
}

IObject *Label(int x, int y, int z, int sx, int sy,
               const char *text, int color, int font_size)
{
    IObject *o = object_new();
    o->type  = LABEL;
    o->name  = strdup(text ? text : "");
    o->x = x; o->y = y; o->z = z;
    o->sx = sx; o->sy = sy;
    o->visible = 1.0f;

    o->args = 3;
    o->OArgs = xcalloc((size_t)o->args, sizeof(void *));
    o->OArgs[0] = strdup(text ? text : "");
    arg_set_int(o, 1, color);
    arg_set_int(o, 2, font_size);
    return o;
}

IObject *Panel(int x, int y, int z, int sx, int sy)
{
    IObject *o = object_new();
    o->type  = PANEL;
    o->name  = strdup("panel");
    o->x = x; o->y = y; o->z = z;
    o->sx = sx; o->sy = sy;
    o->visible = 1.0f;

    o->args = 2;
    o->OArgs = xcalloc((size_t)o->args, sizeof(void *));
    o->OArgs[0] = NULL;                    /* children */
    o->OArgs[1] = xcalloc(1, sizeof(int)); /* count */
    return o;
}

IObject *TextField(int x, int y, int z, int sx, int sy,
                   const char *text, int color)
{
    IObject *o = object_new();
    o->type  = TEXTFIELD;
    o->name  = strdup("textfield");
    o->x = x; o->y = y; o->z = z;
    o->sx = sx; o->sy = sy;
    o->visible = 1.0f;

    o->args = 2;
    o->OArgs = xcalloc((size_t)o->args, sizeof(void *));
    o->OArgs[0] = strdup(text ? text : "");
    arg_set_int(o, 1, color);
    return o;
}

/* ================= дети Panel ================= */

IObject **panel_children(IObject *p)  { return (IObject **)p->OArgs[0]; }
int      *panel_count_ptr(IObject *p) { return (int *)p->OArgs[1]; }

/* ================= рендер ================= */

static void draw_tree(IObject *o, int off_x, int off_y, int z_acc, int depth)
{
    if(!o || o->visible <= 0.001f) return;
    if(depth > BEUI_MAX_DEPTH) return;

    int ax = off_x + o->x;
    int ay = off_y + o->y;
    int az = z_acc + o->z;
    (void)az;

    switch(o->type){
        case BUTTON:
            draw_rect(ax, ay, o->sx, o->sy, arg_int(o, 1));
            draw_text(ax + 4, ay + 4, arg_str(o, 0), 0xFFFFFF, 14);
            break;

        case LABEL:
            draw_text(ax, ay, arg_str(o, 0), arg_int(o, 1), arg_int(o, 2));
            break;

        case PANEL: {
            int cnt = *panel_count_ptr(o);
            if(cnt == 0) return;
            IObject **ch = panel_children(o);
            for(int i = 0; i < cnt; i++)
                draw_tree(ch[i], ax, ay, az, depth + 1);
            break;
        }

        case TEXTFIELD:
            draw_rect(ax, ay, o->sx, o->sy, 0x202020);
            draw_text(ax + 4, ay + 4, arg_str(o, 0), arg_int(o, 1), 14);
            break;
    }
}

/* ================= hit-test ================= */

static void hit_tree(IObject *o, int off_x, int off_y, int z_acc, int depth,
                     int mx, int my, IObject ***out, int *count)
{
    if(!o || o->visible <= 0.001f) return;
    if(depth > BEUI_MAX_DEPTH) return;

    int ax = off_x + o->x;
    int ay = off_y + o->y;
    int az = z_acc + o->z;
    (void)az;

    if(o->type == PANEL){
        int cnt = *panel_count_ptr(o);
        IObject **ch = panel_children(o);
        for(int i = cnt - 1; i >= 0; i--)
            hit_tree(ch[i], ax, ay, az, depth + 1, mx, my, out, count);
    }

    if(o->type == PANEL) return;   /* Panel невидим — клик не ловит */

        int inside = mx >= ax && mx < ax + o->sx &&
        my >= ay && my < ay + o->sy;
    if(inside){
        *out = realloc(*out, (size_t)(*count + 1) * sizeof(IObject *));
        if(!*out){ fprintf(stderr, "beui: нет памяти\n"); exit(1); }
        (*out)[(*count)++] = o;
    }
}

/* ================= корни ================= */

static int is_child(IObject *o)
{
    for(int i = 0; i < g_object_count; i++){
        IObject *p = g_objects[i];
        if(p->type != PANEL) continue;
        IObject **ch = panel_children(p);
        int cnt = *panel_count_ptr(p);
        for(int j = 0; j < cnt; j++)
            if(ch[j] == o) return 1;
    }
    return 0;
}

static int cmp_by_z(const void *a, const void *b)
{
    IObject *pa = *(IObject * const *)a;
    IObject *pb = *(IObject * const *)b;
    return (pa->z > pb->z) - (pa->z < pb->z);
}

static IObject **collect_roots(int *root_count)
{
    IObject **roots = NULL;
    int n = 0;
    for(int i = 0; i < g_object_count; i++){
        if(is_child(g_objects[i])) continue;
        roots = realloc(roots, (size_t)(n + 1) * sizeof(IObject *));
        if(!roots){ fprintf(stderr, "beui: нет памяти\n"); exit(1); }
        roots[n++] = g_objects[i];
    }
    if(n > 1) qsort(roots, (size_t)n, sizeof(IObject *), cmp_by_z);
    *root_count = n;
    return roots;
}

/* ================= публичный рендер ================= */

IObject **render_and_hit(int mx, int my, int *mouse_count)
{
    *mouse_count = 0;
    IObject **mouse = NULL;

    int root_count = 0;
    IObject **roots = collect_roots(&root_count);

    for(int i = 0; i < root_count; i++)
        draw_tree(roots[i], 0, 0, 0, 0);

    for(int i = root_count - 1; i >= 0; i--)
        hit_tree(roots[i], 0, 0, 0, 0, mx, my, &mouse, mouse_count);

    free(roots);
    return mouse;
}

void object_remove(IObject *o)
{
    if(!o) return;
    for(int i = 0; i < g_object_count; i++){
        if(g_objects[i] == o){
            g_objects[i] = g_objects[g_object_count - 1];
            g_object_count--;
            break;
        }
    }
    object_free(o);
}

/* ================= ввод из window.h ================= */

IObject *beui_input(WinWindow *w, int *mouse_count, IObject ***mouse_out)
{
    if(mouse_count) *mouse_count = 0;
    if(mouse_out)   *mouse_out = NULL;

    int mx = 0, my = 0;
    win_pointer_pixels(w, &mx, &my);

    IObject **mouse = render_and_hit(mx, my, mouse_count);
    if(mouse_out) *mouse_out = mouse;

    IObject *clicked = NULL;
    if(win_mouse_clicked(0) && mouse_count && *mouse_count > 0)
        clicked = mouse[0];

    return clicked;
}
