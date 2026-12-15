#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include <time.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>

#define MAX_LINES 2500
#define MAX_FUNCS 128
#define MAX_IMPORTS 64
typedef struct { char name[64]; char param[64]; int start_line; int end_line; } CPlusFunc;
CPlusFunc funcs[MAX_FUNCS]; int func_count = 0;
char imported_files[MAX_IMPORTS][256]; int import_count = 0;

#define MAX_LINE_LEN 512
char all_lines[MAX_LINES][MAX_LINE_LEN]; int total_lines = 0;
char all_lines[MAX_LINES][MAX_LINE_LEN]; int total_lines = 0;
#define MAX_VARS 256
#define MAX_SPRITES 128
#define MAX_UI 128

typedef enum { VAL_NUM, VAL_STR, VAL_BOOL } ValType;

typedef struct {
    char name[64];
    ValType type;
    double num_val;
    char str_val[256];
    bool bool_val;
} Variable;

Variable vars[MAX_VARS];
int var_count = 0;

typedef struct {
    char name[64];
    SDL_Texture *texture;
    int x, y, w, h;
    bool active;
} Sprite;

Sprite sprites[MAX_SPRITES];
int sprite_count = 0;

typedef enum { UI_P, UI_H1, UI_BUTTON, UI_DIV } UIType;

typedef struct {
    char id[64];
    UIType type;
    char text[256];
    int x, y, w, h;
    SDL_Color bg, fg;
    bool active;
} UIElement;

UIElement ui_elems[MAX_UI];
int ui_count = 0;

SDL_Window *win = NULL;
SDL_Renderer *ren = NULL;
TTF_Font *font = NULL;
TTF_Font *font_h1 = NULL;
SDL_Color bg_color = {0, 0, 0, 255};
char window_text[256] = "";
bool window_running = false;
const Uint8 *keyboard_state = NULL;
int mouse_click_x = -1, mouse_click_y = -1;

Variable* find_var(const char *name) {
    for (int i = 0; i < var_count; i++) {
        if (strcmp(vars[i].name, name) == 0) return &vars[i];
    }
    return NULL;
}

void set_num_var(const char *name, double val) {
    Variable *v = find_var(name);
    if (!v && var_count < MAX_VARS) { v = &vars[var_count++]; strncpy(v->name, name, 63); }
    if (v) { v->type = VAL_NUM; v->num_val = val; }
}

void set_str_var(const char *name, const char *val) {
    Variable *v = find_var(name);
    if (!v && var_count < MAX_VARS) { v = &vars[var_count++]; strncpy(v->name, name, 63); }
    if (v) { v->type = VAL_STR; strncpy(v->str_val, val, 255); }
}

void set_bool_var(const char *name, bool val) {
    Variable *v = find_var(name);
    if (!v && var_count < MAX_VARS) { v = &vars[var_count++]; strncpy(v->name, name, 63); }
    if (v) { v->type = VAL_BOOL; v->bool_val = val; }
}

void trim(char *str) {
    char *start = str;
    while (*start == ' ' || *start == '\r' || *start == '\n') start++;
    memmove(str, start, strlen(start) + 1);
    int len = strlen(str);
    while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\r' || str[len - 1] == '\n' || str[len - 1] == ';')) {
        str[--len] = '\0';
    }
}

void format_string(const char *src, char *dst, size_t max_len) {
    size_t di = 0;
    for (size_t si = 0; src[si] != '\0' && di < max_len - 1; si++) {
        if (src[si] == '{') {
            const char *end = strchr(src + si, '}');
            if (end) {
                char vname[64] = {0};
                size_t vlen = end - (src + si + 1);
                if (vlen > 63) vlen = 63;
                strncpy(vname, src + si + 1, vlen);
                trim(vname);
                Variable *v = find_var(vname);
                char val_buf[128] = "";
                if (v) {
                    if (v->type == VAL_NUM) snprintf(val_buf, sizeof(val_buf), "%g", v->num_val);
                    else if (v->type == VAL_STR) snprintf(val_buf, sizeof(val_buf), "%s", v->str_val);
                    else snprintf(val_buf, sizeof(val_buf), "%s", v->bool_val ? "True" : "False");
                }
                for (size_t k = 0; val_buf[k] != '\0' && di < max_len - 1; k++) dst[di++] = val_buf[k];
                si = (size_t)(end - src);
                continue;
            }
        }
        dst[di++] = src[si];
    }
    dst[di] = '\0';
}

double eval_num(const char *expr) {
    char buf[256];
    strncpy(buf, expr, 255);
    trim(buf);

    if (strncmp(buf, "random(", 7) == 0) {
        int a = 0, b = 100;
        sscanf(buf + 7, "%d , %d", &a, &b);
        return (b >= a) ? (a + (rand() % (b - a + 1))) : a;
    }

    char *op = NULL;
    char op_char = 0;
    if ((op = strchr(buf, '+'))) op_char = '+';
    else if ((op = strchr(buf, '-'))) op_char = '-';
    else if ((op = strchr(buf, '*'))) op_char = '*';
    else if ((op = strchr(buf, '/'))) op_char = '/';

    if (op && op != buf) {
        *op = '\0';
        double left = eval_num(buf);
        double right = eval_num(op + 1);
        if (op_char == '+') return left + right;
        if (op_char == '-') return left - right;
        if (op_char == '*') return left * right;
        if (op_char == '/') return right != 0 ? left / right : 0;
    }

    Variable *v = find_var(buf);
    if (v && v->type == VAL_NUM) return v->num_val;
    return atof(buf);
}

bool eval_bool(const char *expr) {
    char buf[256];
    strncpy(buf, expr, 255);
    trim(buf);

    if (strcasecmp(buf, "True") == 0 || strcmp(buf, "1") == 0) return true;
    if (strcasecmp(buf, "False") == 0 || strcmp(buf, "0") == 0) return false;

    if (strncmp(buf, "index.click(", 12) == 0) {
        char id[64] = {0};
        sscanf(buf + 12, "%63[^)])", id);
        trim(id);
        if (id[0] == '"') {
            memmove(id, id + 1, strlen(id));
            if (id[strlen(id) - 1] == '"') id[strlen(id) - 1] = '\0';
        }
        if (mouse_click_x >= 0 && mouse_click_y >= 0) {
            for (int i = 0; i < ui_count; i++) {
                if (ui_elems[i].active && strcmp(ui_elems[i].id, id) == 0) {
                    if (mouse_click_x >= ui_elems[i].x && mouse_click_x <= ui_elems[i].x + ui_elems[i].w &&
                        mouse_click_y >= ui_elems[i].y && mouse_click_y <= ui_elems[i].y + ui_elems[i].h) {
                        mouse_click_x = -1; mouse_click_y = -1;
                        return true;
                    }
                }
            }
        }
        return false;
    }

    if (strncmp(buf, "KEY(", 4) == 0) {
        char key_name[32] = {0};
        sscanf(buf + 4, "%31[^)])", key_name);
        trim(key_name);
        keyboard_state = SDL_GetKeyboardState(NULL);
        if (keyboard_state) {
            SDL_Scancode sc = SDL_GetScancodeFromName(key_name);
            if (sc != SDL_SCANCODE_UNKNOWN) return keyboard_state[sc] != 0;
        }
        return false;
    }

    if (strncmp(buf, "logic.NOT(", 10) == 0) {
        char inner[128] = {0};
        strncpy(inner, buf + 10, strlen(buf + 10) - 1);
        return !eval_bool(inner);
    }
    if (strncmp(buf, "logic.OR(", 9) == 0) {
        char inner[128] = {0};
        strncpy(inner, buf + 9, strlen(buf + 9) - 1);
        char *comma = strchr(inner, ',');
        if (comma) { *comma = '\0'; return eval_bool(inner) || eval_bool(comma + 1); }
    }
    if (strncmp(buf, "logic.AND(", 10) == 0) {
        char inner[128] = {0};
        strncpy(inner, buf + 10, strlen(buf + 10) - 1);
        char *comma = strchr(inner, ',');
        if (comma) { *comma = '\0'; return eval_bool(inner) && eval_bool(comma + 1); }
    }

    Variable *v = find_var(buf);
    if (v) {
        if (v->type == VAL_BOOL) return v->bool_val;
        if (v->type == VAL_NUM) return v->num_val != 0;
    }
    return false;
}

bool check_condition(const char *raw_cond) {
    char cond[256];
    strncpy(cond, raw_cond, 255);
    trim(cond);

    char *op = NULL;
    int op_type = 0;
    if ((op = strstr(cond, "!="))) { op_type = 2; *op = '\0'; op += 2; }
    else if ((op = strchr(cond, '='))) { op_type = 1; *op = '\0'; op += 1; }
    else if ((op = strchr(cond, '<'))) { op_type = 3; *op = '\0'; op += 1; }
    else if ((op = strchr(cond, '>'))) { op_type = 4; *op = '\0'; op += 1; }

    if (!op_type) return eval_bool(cond);

    char left_str[128], right_str[128];
    strncpy(left_str, cond, 127);
    strncpy(right_str, op, 127);
    trim(left_str);
    trim(right_str);

    if (op_type == 3) return eval_num(left_str) < eval_num(right_str);
    if (op_type == 4) return eval_num(left_str) > eval_num(right_str);

    Variable *v_left = find_var(left_str);
    Variable *v_right = find_var(right_str);
    bool equal = false;

    if (v_left) {
        if (v_right) {
            if (v_left->type == VAL_NUM && v_right->type == VAL_NUM) equal = (v_left->num_val == v_right->num_val);
            else if (v_left->type == VAL_STR && v_right->type == VAL_STR) equal = (strcmp(v_left->str_val, v_right->str_val) == 0);
            else if (v_left->type == VAL_BOOL && v_right->type == VAL_BOOL) equal = (v_left->bool_val == v_right->bool_val);
        } else if (right_str[0] == '"') {
            char clean_str[128] = {0};
            strncpy(clean_str, right_str + 1, strlen(right_str) - 2);
            equal = (v_left->type == VAL_STR && strcmp(v_left->str_val, clean_str) == 0);
        } else if (strcasecmp(right_str, "True") == 0 || strcasecmp(right_str, "False") == 0) {
            bool target = (strcasecmp(right_str, "True") == 0);
            equal = (v_left->type == VAL_BOOL && v_left->bool_val == target);
        } else {
            equal = (v_left->type == VAL_NUM && v_left->num_val == eval_num(right_str));
        }
    } else equal = (eval_bool(left_str) == eval_bool(right_str));

    return (op_type == 1) ? equal : !equal;
}

void render_frame() {
    if (!win || !ren) return;
    SDL_SetRenderDrawColor(ren, bg_color.r, bg_color.g, bg_color.b, 255);
    SDL_RenderClear(ren);

    for (int i = 0; i < sprite_count; i++) {
        if (sprites[i].active && sprites[i].texture) {
            SDL_Rect dst = {sprites[i].x, sprites[i].y, sprites[i].w, sprites[i].h};
            SDL_RenderCopy(ren, sprites[i].texture, NULL, &dst);
        }
    }

    for (int i = 0; i < ui_count; i++) {
        if (!ui_elems[i].active) continue;
        UIElement *el = &ui_elems[i];
        char rendered_text[256];
        format_string(el->text, rendered_text, sizeof(rendered_text));

        if (el->type == UI_DIV || el->type == UI_BUTTON) {
            SDL_Rect box = {el->x, el->y, el->w, el->h};
            SDL_SetRenderDrawColor(ren, el->bg.r, el->bg.g, el->bg.b, 255);
            SDL_RenderFillRect(ren, &box);
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 180);
            SDL_RenderDrawRect(ren, &box);
        }

        TTF_Font *use_font = (el->type == UI_H1 && font_h1) ? font_h1 : font;
        if (strlen(rendered_text) > 0 && use_font) {
            SDL_Surface *surf = TTF_RenderUTF8_Blended(use_font, rendered_text, el->fg);
            if (surf) {
                SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, surf);
                int tx = (el->type == UI_BUTTON) ? el->x + (el->w - surf->w) / 2 : el->x;
                int ty = (el->type == UI_BUTTON) ? el->y + (el->h - surf->h) / 2 : el->y;
                SDL_Rect dst = {tx, ty, surf->w, surf->h};
                SDL_RenderCopy(ren, tex, NULL, &dst);
                SDL_DestroyTexture(tex);
                SDL_FreeSurface(surf);
            }
        }
    }

    if (strlen(window_text) > 0 && font) {
        char formatted[256];
        format_string(window_text, formatted, sizeof(formatted));
        SDL_Color white = {255, 255, 255, 255};
        SDL_Surface *surf = TTF_RenderUTF8_Blended(font, formatted, white);
        if (surf) {
            SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, surf);
            SDL_Rect dst = {15, 15, surf->w, surf->h};
            SDL_RenderCopy(ren, tex, NULL, &dst);
            SDL_DestroyTexture(tex);
            SDL_FreeSurface(surf);
        }
    }
    SDL_RenderPresent(ren);
}

void poll_window_events() {
    if (!win) return;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) window_running = false;
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            mouse_click_x = e.button.x;
            mouse_click_y = e.button.y;
        }
    }
}

void cplus_wait(double seconds) {
    Uint32 ms = (Uint32)(seconds * 1000.0);
    if (!win) { SDL_Delay(ms); return; }
    Uint32 start = SDL_GetTicks();
    while (window_running && (SDL_GetTicks() - start) < ms) {
        poll_window_events();
        render_frame();
        SDL_Delay(10);
    }
}

UIElement* get_or_create_ui(const char *id, UIType type) {
    for (int i = 0; i < ui_count; i++) {
        if (strcmp(ui_elems[i].id, id) == 0) return &ui_elems[i];
    }
    if (ui_count < MAX_UI) {
        UIElement *el = &ui_elems[ui_count++];
        strncpy(el->id, id, 63);
        el->type = type; el->active = true;
        el->fg = (SDL_Color){255, 255, 255, 255};
        el->bg = (SDL_Color){59, 130, 246, 255};
        return el;
    }
    return NULL;
}


void run_block(int start_idx, int end_idx, int indent_level);

void load_cplus_file(const char *filename) {
    for (int i = 0; i < import_count; i++) if (strcmp(imported_files[i], filename) == 0) return;
    if (import_count < MAX_IMPORTS) strncpy(imported_files[import_count++], filename, 255);

    FILE *f = fopen(filename, "r");
    if (!f) {
        char alt[264];
        snprintf(alt, sizeof(alt), "%s.cplus", filename);
        f = fopen(alt, "r");
        if (!f) { snprintf(alt, sizeof(alt), "libs/%s.cplus", filename); f = fopen(alt, "r"); }
    }
    if (!f) { printf("[C+ Ошибка import]: Не найден модуль '%s'\n", filename); return; }

    char raw[MAX_LINE_LEN];
    while (fgets(raw, MAX_LINE_LEN, f)) {
        char check[MAX_LINE_LEN]; strncpy(check, raw, MAX_LINE_LEN - 1); trim(check);
        if (strncmp(check, "import ", 7) == 0) {
            char mod[256] = {0}; strncpy(mod, check + 7, 255); trim(mod);
            if (mod[0] == '"') { memmove(mod, mod + 1, strlen(mod)); if (mod[strlen(mod) - 1] == '"') mod[strlen(mod) - 1] = '\0'; }
            load_cplus_file(mod);
        } else if (total_lines < MAX_LINES) strncpy(all_lines[total_lines++], raw, MAX_LINE_LEN - 1);
    }
    fclose(f);
}

void execute_single_command(const char *raw_line) {
    char line[MAX_LINE_LEN]; strncpy(line, raw_line, MAX_LINE_LEN - 1); trim(line);
    if (strlen(line) == 0 || line[0] == '#') return;

    if (strncmp(line, "wait(", 5) == 0) {
        char inner[64] = {0}; strncpy(inner, line + 5, strlen(line + 5) - 1); cplus_wait(eval_num(inner)); return;
    }

    char *paren_open = strchr(line, '(');
    if (paren_open && line[strlen(line) - 1] == ')') {
        char fname[64] = {0}; size_t flen = paren_open - line;
        if (flen > 0 && flen < 63) {
            strncpy(fname, line, flen); trim(fname);
            for (int f_i = 0; f_i < func_count; f_i++) {
                if (strcmp(funcs[f_i].name, fname) == 0) {
                    char arg[256] = {0}; strncpy(arg, paren_open + 1, strlen(paren_open + 1) - 1); trim(arg);
                    if (strlen(funcs[f_i].param) > 0 && strlen(arg) > 0) {
                        if (arg[0] == '"') {
                            char clean[256] = {0}, formatted[256] = {0};
                            strncpy(clean, arg + 1, strlen(arg) - 2); format_string(clean, formatted, sizeof(formatted));
                            set_str_var(funcs[f_i].param, formatted);
                        } else if (strcasecmp(arg, "True") == 0 || strcasecmp(arg, "False") == 0) set_bool_var(funcs[f_i].param, eval_bool(arg));
                        else {
                            Variable *ex = find_var(arg);
                            if (ex && ex->type == VAL_STR) set_str_var(funcs[f_i].param, ex->str_val);
                            else if (ex && ex->type == VAL_BOOL) set_bool_var(funcs[f_i].param, ex->bool_val);
                            else set_num_var(funcs[f_i].param, eval_num(arg));
                        }
                    }
                    run_block(funcs[f_i].start_line, funcs[f_i].end_line, 1); return;
                }
            }
        }
    }

    char *var_start = NULL;
    if (strncmp(line, "let ", 4) == 0 || strncmp(line, "var ", 4) == 0) var_start = line + 4;
    else if (strncmp(line, "const ", 6) == 0) var_start = line + 6;
    if (var_start) {
        char *eq = strchr(var_start, '=');
        if (eq) {
            *eq = '\0'; char name[64], val_str[256]; strncpy(name, var_start, 63); strncpy(val_str, eq + 1, 255); trim(name); trim(val_str);
            if (strncmp(val_str, "input(", 6) == 0) {
                char prompt[128] = {0}; strncpy(prompt, val_str + 6, strlen(val_str + 6) - 1); trim(prompt);
                if (prompt[0] == '"') { prompt[strlen(prompt) - 1] = '\0'; printf("%s", prompt + 1); fflush(stdout); }
                char user_in[256] = {0}; if (fgets(user_in, sizeof(user_in), stdin)) { trim(user_in); set_str_var(name, user_in); }
                return;
            }
            if (val_str[0] == '"') { char clean[256] = {0}, fmt[256] = {0}; strncpy(clean, val_str + 1, strlen(val_str) - 2); format_string(clean, fmt, sizeof(fmt)); set_str_var(name, fmt); }
            else if (strncmp(val_str, "logic.", 6) == 0 || strncmp(val_str, "KEY(", 4) == 0 || strncmp(val_str, "index.click(", 12) == 0 || strcasecmp(val_str, "True") == 0 || strcasecmp(val_str, "False") == 0) set_bool_var(name, eval_bool(val_str));
            else set_num_var(name, eval_num(val_str));
        }
        return;
    }

    if (strncmp(line, "print(", 6) == 0 || strncmp(line, "console.log(", 12) == 0) {
        int off = (line[0] == 'p') ? 6 : 12; char inner[256] = {0}; strncpy(inner, line + off, strlen(line + off) - 1); trim(inner);
        if (inner[0] == '"') { inner[strlen(inner) - 1] = '\0'; char fmt[256]; format_string(inner + 1, fmt, sizeof(fmt)); printf("%s\n", fmt); }
        else { Variable *v = find_var(inner); if (v) { if (v->type == VAL_NUM) printf("%g\n", v->num_val); else if (v->type == VAL_STR) printf("%s\n", v->str_val); else printf("%s\n", v->bool_val ? "True" : "False"); } else printf("%g\n", eval_num(inner)); }
        return;
    }

    if (strncmp(line, "window(", 7) == 0) {
        int w = 400, h = 300; sscanf(line + 7, "%d , %d", &w, &h);
        if (!win) { SDL_Init(SDL_INIT_VIDEO); IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG); TTF_Init(); win = SDL_CreateWindow("C+ Engine Window", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, SDL_WINDOW_SHOWN); ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED); font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 18); font_h1 = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 30); window_running = true; render_frame(); }
        return;
    }
    if (strncmp(line, "window.color(", 13) == 0) { int r = 0, g = 0, b = 0; sscanf(line + 13, "\"%d , %d , %d\"", &r, &g, &b); bg_color = (SDL_Color){(Uint8)r, (Uint8)g, (Uint8)b, 255}; render_frame(); return; }
    if (strncmp(line, "print.window(", 13) == 0) { char inner[256] = {0}; strncpy(inner, line + 13, strlen(line + 13) - 1); trim(inner); if (inner[0] == '"') { inner[strlen(inner) - 1] = '\0'; strncpy(window_text, inner + 1, 255); } render_frame(); return; }
    if (strncmp(line, "index.p(", 8) == 0 || strncmp(line, "index.h1(", 9) == 0) {
        bool is_h1 = (line[6] == 'h'); char args[256] = {0}; strncpy(args, line + (is_h1 ? 9 : 8), strlen(line + (is_h1 ? 9 : 8)) - 1);
        char *q1 = strchr(args, '"'), *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
        if (q1 && q2) { *q2 = '\0'; int x = 20, y = 50; sscanf(q2 + 1, " , %d , %d", &x, &y); char aid[32]; snprintf(aid, sizeof(aid), "txt_%d", ui_count); UIElement *el = get_or_create_ui(aid, is_h1 ? UI_H1 : UI_P); if (el) { strncpy(el->text, q1 + 1, 255); el->x = x; el->y = y; render_frame(); } }
        return;
    }
    if (strncmp(line, "index.button(", 13) == 0) { char id[64] = {0}, text[128] = {0}; int x = 20, y = 100, w = 140, h = 40; if (sscanf(line + 13, "\"%63[^\"]\" , \"%127[^\"]\" , %d , %d , %d , %d", id, text, &x, &y, &w, &h) >= 4) { UIElement *el = get_or_create_ui(id, UI_BUTTON); if (el) { strncpy(el->text, text, 255); el->x = x; el->y = y; el->w = w; el->h = h; render_frame(); } } return; }
    if (strncmp(line, "index.div(", 10) == 0) { char id[64] = {0}; int x = 0, y = 0, w = 100, h = 100, r = 40, g = 40, b = 60; if (sscanf(line + 10, "\"%63[^\"]\" , %d , %d , %d , %d , \"%d , %d , %d\"", id, &x, &y, &w, &h, &r, &g, &b) >= 5) { UIElement *el = get_or_create_ui(id, UI_DIV); if (el) { el->text[0] = '\0'; el->x = x; el->y = y; el->w = w; el->h = h; el->bg = (SDL_Color){(Uint8)r, (Uint8)g, (Uint8)b, 255}; render_frame(); } } return; }
    if (strncmp(line, "index.text(", 11) == 0) { char id[64] = {0}, text[256] = {0}; if (sscanf(line + 11, "\"%63[^\"]\" , \"%255[^\"]\"", id, text) == 2) { for (int i = 0; i < ui_count; i++) if (strcmp(ui_elems[i].id, id) == 0) { strncpy(ui_elems[i].text, text, 255); render_frame(); break; } } return; }
    if (strncmp(line, "window.draw.", 12) == 0) {
        char *colon = strchr(line + 12, ':'), *paren = strchr(line + 12, '(');
        if (colon && paren && ren) { char name[64] = {0}; strncpy(name, colon + 1, paren - colon - 1); trim(name); char path[256] = {0}; strncpy(path, paren + 1, strlen(paren + 1) - 1); trim(path); if (path[strlen(path) - 1] == '/') path[strlen(path) - 1] = '\0'; SDL_Texture *tex = IMG_LoadTexture(ren, path); if (tex && sprite_count < MAX_SPRITES) { Sprite *sp = &sprites[sprite_count++]; strncpy(sp->name, name, 63); sp->texture = tex; sp->x = 0; sp->y = 0; SDL_QueryTexture(tex, NULL, NULL, &sp->w, &sp->h); sp->active = true; render_frame(); } }
        return;
    }
    if (strncmp(line, "index.img(", 10) == 0 && ren) { char name[64] = {0}, path[256] = {0}; int x = 0, y = 0; if (sscanf(line + 10, "\"%63[^\"]\" , \"%255[^\"]\" , %d , %d", name, path, &x, &y) >= 2) { SDL_Texture *tex = IMG_LoadTexture(ren, path); if (tex && sprite_count < MAX_SPRITES) { Sprite *sp = &sprites[sprite_count++]; strncpy(sp->name, name, 63); sp->texture = tex; sp->x = x; sp->y = y; SDL_QueryTexture(tex, NULL, NULL, &sp->w, &sp->h); sp->active = true; render_frame(); } } return; }
    if (strncmp(line, "window.draw:", 12) == 0) {
        char *dot_move = strstr(line + 12, ".move(");
        if (dot_move) { char name[64] = {0}; strncpy(name, line + 12, dot_move - (line + 12)); trim(name); char args[64] = {0}; strncpy(args, dot_move + 6, strlen(dot_move + 6) - 1); char *comma = strchr(args, ','); if (comma) { *comma = '\0'; int nx = (int)eval_num(args), ny = (int)eval_num(comma + 1); for (int i = 0; i < sprite_count; i++) if (strcmp(sprites[i].name, name) == 0) { sprites[i].x = nx; sprites[i].y = ny; } render_frame(); } }
        return;
    }
}

int count_tabs(const char *s) { int t = 0; while (s[t] == '\t') t++; return t; }

void run_block(int start_idx, int end_idx, int indent_level) {
    int i = start_idx;
    while (i < end_idx) {
        if (win && !window_running) break;
        int tabs = count_tabs(all_lines[i]);
        char line[MAX_LINE_LEN]; strncpy(line, all_lines[i] + tabs, MAX_LINE_LEN - 1); trim(line);
        if (strlen(line) == 0 || line[0] == '#' || tabs != indent_level) { i++; continue; }

        if (strncmp(line, "func ", 5) == 0) {
            char header[128] = {0}; strncpy(header, line + 5, 127);
            char *p1 = strchr(header, '('), *p2 = p1 ? strchr(p1, ')') : NULL;
            int body_start = i + 1, body_end = body_start;
            while (body_end < end_idx && count_tabs(all_lines[body_end]) > indent_level) body_end++;
            if (p1 && func_count < MAX_FUNCS) {
                *p1 = '\0'; if (p2) *p2 = '\0';
                CPlusFunc *fn = &funcs[func_count++];
                strncpy(fn->name, header, 63); trim(fn->name);
                strncpy(fn->param, p1 + 1, 63); trim(fn->param);
                fn->start_line = body_start; fn->end_line = body_end;
            }
            i = body_end; continue;
        }
        if (strncmp(line, "if ", 3) == 0) {
            bool ok = check_condition(line + 3);
            int b_start = i + 1, b_end = b_start;
            while (b_end < end_idx && count_tabs(all_lines[b_end]) > indent_level) b_end++;
            if (ok) run_block(b_start, b_end, indent_level + 1);
            i = b_end; continue;
        }
        if (strncmp(line, "for ", 4) == 0) {
            char vname[64] = {0}; int s_v = 0, e_v = 0, b_start = i + 1, b_end = b_start;
            while (b_end < end_idx && count_tabs(all_lines[b_end]) > indent_level) b_end++;
            if (sscanf(line + 4, "%63s = %d to %d", vname, &s_v, &e_v) == 3) {
                for (int val = s_v; val <= e_v; val++) {
                    if (win) { poll_window_events(); if (!window_running) break; }
                    set_num_var(vname, val); run_block(b_start, b_end, indent_level + 1);
                }
            }
            i = b_end; continue;
        }
        if (strncmp(line, "while ", 6) == 0) {
            int b_start = i + 1, b_end = b_start;
            while (b_end < end_idx && count_tabs(all_lines[b_end]) > indent_level) b_end++;
            while (check_condition(line + 6)) {
                if (win) { poll_window_events(); if (!window_running) break; }
                run_block(b_start, b_end, indent_level + 1);
                if (win) { render_frame(); SDL_Delay(5); }
            }
            i = b_end; continue;
        }
        execute_single_command(line); i++;
    }
}

int main(int argc, char **argv) {
    srand((unsigned int)time(NULL));
    if (argc < 2) { printf("Использование: ./cplus <файл.cplus>\n"); return 1; }
    load_cplus_file(argv[1]);
    run_block(0, total_lines, 0);
    if (window_running) {
        while (window_running) { poll_window_events(); render_frame(); SDL_Delay(16); }
        for (int i = 0; i < sprite_count; i++) if (sprites[i].texture) SDL_DestroyTexture(sprites[i].texture);
        if (font) TTF_CloseFont(font); if (font_h1) TTF_CloseFont(font_h1);
        SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); TTF_Quit(); IMG_Quit(); SDL_Quit();
    }
    return 0;
}
