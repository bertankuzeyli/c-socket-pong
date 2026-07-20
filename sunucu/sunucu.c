// Pong - Sunucu (Linux / POSIX)
// Oyun mantigi burada calisir: top fizigi, carpismalar, skor.
// Sol raketi sunucu oyuncusu (W/S), sag raketi istemci (W/S) oynatir.
// Her karede tam oyun durumu istemciye gonderilir; iki taraf da oyunu gorur.
//
// Derleme:  gcc sunucu.c -o sunucu
// Calistirma: ./sunucu   (once bunu baslat, sonra istemciyi)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

#define WIDTH     60
#define HEIGHT    20
#define RACKET_H  4
#define PORT      5000
#define FRAME_US  30000   // ~33 FPS

// Iki taraf arasinda gonderilen tam oyun durumu.
typedef struct {
    int32_t r1y, r2y;   // raket ust kose y konumlari
    int32_t bx, by;     // top konumu
    int32_t s1, s2;     // skorlar
} GameState;

static struct termios orig_termios;
static int term_saved = 0;

static void restore_terminal(void) {
    if (term_saved) tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    printf("\033[?25h");                 // imleci geri goster
    printf("\033[%d;1H\n", HEIGHT + 4);  // tahtanin altina in
    fflush(stdout);
}

static void on_signal(int sig) {
    (void)sig;
    restore_terminal();
    _exit(0);
}

static void enable_raw_mode(void) {
    tcgetattr(STDIN_FILENO, &orig_termios);
    term_saved = 1;
    atexit(restore_terminal);
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ICANON | ECHO);   // satir tamponlama ve echo kapali
    raw.c_cc[VMIN]  = 0;               // read() bloklamaz
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

// Tum tahtayi bir tampona cizip tek seferde basar (titremeyi onler).
static void render(const GameState *g) {
    char buf[HEIGHT][WIDTH + 1];
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            char c = ' ';
            if (y == 0 || y == HEIGHT - 1)      c = '=';
            else if (x == 0 || x == WIDTH - 1)  c = '|';
            buf[y][x] = c;
        }
        buf[y][WIDTH] = '\0';
    }
    for (int i = 0; i < RACKET_H; i++) {
        int y1 = g->r1y + i, y2 = g->r2y + i;
        if (y1 > 0 && y1 < HEIGHT - 1) buf[y1][1]         = '#';
        if (y2 > 0 && y2 < HEIGHT - 1) buf[y2][WIDTH - 2] = '#';
    }
    if (g->by > 0 && g->by < HEIGHT - 1 && g->bx > 0 && g->bx < WIDTH - 1)
        buf[g->by][g->bx] = 'O';

    printf("\033[H");   // imleci sol uste al (temizlemeden ustune yaz)
    printf("  PONG      Sol (W/S): %-3d      Sag (W/S): %-3d\n", g->s1, g->s2);
    for (int y = 0; y < HEIGHT; y++) printf("%s\n", buf[y]);
    printf("  Cikis: q\n");
    fflush(stdout);
}

int main(void) {
    signal(SIGINT,  on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);   // istemci kopunca program cokmesin

    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) { perror("socket"); return 1; }

    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); return 1;
    }
    if (listen(listen_fd, 1) < 0) { perror("listen"); return 1; }

    printf("Istemci bekleniyor (port %d)...\n", PORT);
    fflush(stdout);

    int cli = accept(listen_fd, NULL, NULL);
    if (cli < 0) { perror("accept"); return 1; }

    setsockopt(cli, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
    fcntl(cli, F_SETFL, O_NONBLOCK);   // istemci tuslarini bloklamadan oku

    enable_raw_mode();
    printf("\033[2J\033[?25l");   // ekrani temizle + imleci gizle
    srand((unsigned)time(NULL));

    GameState g;
    g.r1y = g.r2y = HEIGHT / 2 - RACKET_H / 2;
    g.bx  = WIDTH / 2;  g.by = HEIGHT / 2;
    g.s1  = g.s2 = 0;
    int dirX = (rand() & 1) ? 1 : -1;
    int dirY = (rand() & 1) ? 1 : -1;

    int running = 1;
    while (running) {
        // --- Sunucu oyuncusunun klavyesi (sol raket) ---
        char c;
        while (read(STDIN_FILENO, &c, 1) == 1) {
            if (c == 'q' || c == 'Q') { running = 0; break; }
            if ((c == 'w' || c == 'W') && g.r1y > 1)                    g.r1y--;
            else if ((c == 's' || c == 'S') && g.r1y < HEIGHT - 1 - RACKET_H) g.r1y++;
        }
        if (!running) break;

        // --- Istemci tuslari (sag raket) ---
        char kb;
        ssize_t n;
        while ((n = recv(cli, &kb, 1, 0)) > 0) {
            if ((kb == 'w' || kb == 'W') && g.r2y > 1)                    g.r2y--;
            else if ((kb == 's' || kb == 'S') && g.r2y < HEIGHT - 1 - RACKET_H) g.r2y++;
        }
        if (n == 0) break;   // istemci baglantiyi kapatti

        // --- Top hareketi ---
        g.bx += dirX;
        g.by += dirY;

        // Ust/alt duvar
        if (g.by <= 1)          { g.by = 1;          dirY = 1;  }
        if (g.by >= HEIGHT - 2) { g.by = HEIGHT - 2; dirY = -1; }

        // Raket carpismalari (topun yonune gore)
        if (dirX < 0 && g.bx <= 2 &&
            g.by >= g.r1y && g.by < g.r1y + RACKET_H) dirX = 1;
        if (dirX > 0 && g.bx >= WIDTH - 3 &&
            g.by >= g.r2y && g.by < g.r2y + RACKET_H) dirX = -1;

        // Sayi: top kenardan kacti mi?
        if (g.bx <= 1) {
            g.s2++;
            g.bx = WIDTH / 2; g.by = HEIGHT / 2;
            dirX = 1; dirY = (rand() & 1) ? 1 : -1;
        } else if (g.bx >= WIDTH - 2) {
            g.s1++;
            g.bx = WIDTH / 2; g.by = HEIGHT / 2;
            dirX = -1; dirY = (rand() & 1) ? 1 : -1;
        }

        render(&g);

        if (send(cli, &g, sizeof(g), 0) <= 0) break;   // istemci gitti
        usleep(FRAME_US);
    }

    close(cli);
    close(listen_fd);
    return 0;
}

// Created by Bertan Kuzeyli - Linux surumu
