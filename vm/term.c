/* Terminal host: renders the 128x128 screen as 128x64 half-block cells
 * (▀ with 24-bit fg=top pixel, bg=bottom pixel) and reads raw-mode keys.
 * Terminals report key-down repeats but never key-up, so a held button
 * is a small decay counter that autorepeat keeps refreshing. */
#include "term.h"
#include "ppu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>

#define HOLD_FRAMES 5

typedef struct {
    struct termios saved;
    int hold[6]; /* per-button decay counters */
    char *fb;    /* frame text buffer */
} Term;

static bool term_poll(Host *host, uint8_t *held) {
    Term *t = host->ud;
    char buf[64];
    ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
    for (ssize_t i = 0; i < n; i++) {
        char c = buf[i];
        int b = -1;
        if (c == 27 && i + 2 < n && buf[i+1] == '[') { /* arrow keys */
            switch (buf[i+2]) { case 'D': b = 0; break; case 'C': b = 1; break;
                                case 'A': b = 2; break; case 'B': b = 3; break; }
            if (b >= 0) i += 2;
        }
        else if (c == 'a') b = 0; else if (c == 'd') b = 1;
        else if (c == 'w') b = 2; else if (c == 's') b = 3;
        else if (c == 'z' || c == 'n') b = 4;
        else if (c == 'x' || c == 'm') b = 5;
        else if (c == 'q' || c == 3) return false; /* q or ctrl-c */
        if (b >= 0) t->hold[b] = HOLD_FRAMES;
    }
    *held = 0;
    for (int b = 0; b < 6; b++)
        if (t->hold[b] > 0) { t->hold[b]--; *held |= (uint8_t)(1 << b); }
    return true;
}

static char *append(char *p, const char *s) {
    size_t n = strlen(s);
    memcpy(p, s, n);
    return p + n;
}

static void term_present(Host *host, VM *vm) {
    Term *t = host->ud;
    char *p = t->fb;
    p = append(p, "\x1b[H");
    int last_top = -1, last_bot = -1;
    for (int y = 0; y < SCREEN_H; y += 2) {
        for (int x = 0; x < SCREEN_W; x++) {
            int top = ppu_pget(vm, x, y), bot = ppu_pget(vm, x, y + 1);
            if (top != last_top || bot != last_bot) { /* only emit color changes */
                const uint8_t *tc = ppu_palette[top], *bc = ppu_palette[bot];
                p += snprintf(p, 64, "\x1b[38;2;%d;%d;%d;48;2;%d;%d;%dm",
                              tc[0], tc[1], tc[2], bc[0], bc[1], bc[2]);
                last_top = top; last_bot = bot;
            }
            p = append(p, "\xe2\x96\x80"); /* ▀ */
        }
        p = append(p, "\x1b[0m\r\n");
        last_top = last_bot = -1;
    }
    fwrite(t->fb, 1, (size_t)(p - t->fb), stdout);
    fflush(stdout);
}

bool term_host_open(Host *host) {
    if (!isatty(STDIN_FILENO)) return false;
    Term *t = calloc(1, sizeof(Term));
    t->fb = malloc(64 * 128 * 32 + 1024);
    tcgetattr(STDIN_FILENO, &t->saved);
    struct termios raw = t->saved;
    raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    fcntl(STDIN_FILENO, F_SETFL, fcntl(STDIN_FILENO, F_GETFL) | O_NONBLOCK);
    printf("\x1b[?1049h\x1b[?25l"); /* alt screen, hide cursor */
    fflush(stdout);
    host->poll = term_poll;
    host->present = term_present;
    host->ud = t;
    return true;
}

void term_host_close(Host *host) {
    Term *t = host->ud;
    if (!t) return;
    printf("\x1b[?25h\x1b[?1049l"); /* restore */
    fflush(stdout);
    tcsetattr(STDIN_FILENO, TCSANOW, &t->saved);
    free(t->fb);
    free(t);
    host->ud = NULL;
}
