// Pong - Server (Linux / POSIX)
// The game logic runs here: ball physics, collisions, score.
// The server player moves the left paddle (W/S), the client moves the right one (W/S).
// The full game state is sent to the client every frame, so both sides see the game.
//
// Build:  gcc server.c -o server
// Run:    ./server   (start this first, then the client)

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

// Full game state sent from the server to the client.
typedef struct {
    int32_t r1y, r2y;   // y positions of the paddle tops
    int32_t bx, by;     // ball position
    int32_t s1, s2;     // scores
} GameState;

static struct termios orig_termios;
static int term_saved = 0;

static void restore_terminal(void) {
    if (term_saved) tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    printf("\033[?25h");                 // show the cursor again
    printf("\033[%d;1H\n", HEIGHT + 4);  // move below the board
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
    raw.c_lflag &= ~(ICANON | ECHO);   // line buffering and echo off
    raw.c_cc[VMIN]  = 0;               // read() does not block
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

// Draws the whole board into a buffer and prints it at once (prevents flicker).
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

    printf("\033[H");   // move the cursor to the top left (overwrite without clearing)
    printf("  PONG      Left (W/S): %-3d      Right (W/S): %-3d\n", g->s1, g->s2);
    for (int y = 0; y < HEIGHT; y++) printf("%s\n", buf[y]);
    printf("  Quit: q\n");
    fflush(stdout);
}

int main(void) {
    signal(SIGINT,  on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);   // do not crash when the client disconnects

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

    printf("Waiting for client (port %d)...\n", PORT);
    fflush(stdout);

    int cli = accept(listen_fd, NULL, NULL);
    if (cli < 0) { perror("accept"); return 1; }

    setsockopt(cli, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
    fcntl(cli, F_SETFL, O_NONBLOCK);   // read client keys without blocking

    enable_raw_mode();
    printf("\033[2J\033[?25l");   // clear the screen + hide the cursor
    srand((unsigned)time(NULL));

    GameState g;
    g.r1y = g.r2y = HEIGHT / 2 - RACKET_H / 2;
    g.bx  = WIDTH / 2;  g.by = HEIGHT / 2;
    g.s1  = g.s2 = 0;
    int dirX = (rand() & 1) ? 1 : -1;
    int dirY = (rand() & 1) ? 1 : -1;

    int running = 1;
    while (running) {
        // --- Server player keyboard (left paddle) ---
        char c;
        while (read(STDIN_FILENO, &c, 1) == 1) {
            if (c == 'q' || c == 'Q') { running = 0; break; }
            if ((c == 'w' || c == 'W') && g.r1y > 1)                    g.r1y--;
            else if ((c == 's' || c == 'S') && g.r1y < HEIGHT - 1 - RACKET_H) g.r1y++;
        }
        if (!running) break;

        // --- Client keys (right paddle) ---
        char kb;
        ssize_t n;
        while ((n = recv(cli, &kb, 1, 0)) > 0) {
            if ((kb == 'w' || kb == 'W') && g.r2y > 1)                    g.r2y--;
            else if ((kb == 's' || kb == 'S') && g.r2y < HEIGHT - 1 - RACKET_H) g.r2y++;
        }
        if (n == 0) break;   // client closed the connection

        // --- Ball movement ---
        g.bx += dirX;
        g.by += dirY;

        // Top/bottom wall
        if (g.by <= 1)          { g.by = 1;          dirY = 1;  }
        if (g.by >= HEIGHT - 2) { g.by = HEIGHT - 2; dirY = -1; }

        // Paddle collisions (based on ball direction)
        if (dirX < 0 && g.bx <= 2 &&
            g.by >= g.r1y && g.by < g.r1y + RACKET_H) dirX = 1;
        if (dirX > 0 && g.bx >= WIDTH - 3 &&
            g.by >= g.r2y && g.by < g.r2y + RACKET_H) dirX = -1;

        // Point: did the ball get past an edge?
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

        if (send(cli, &g, sizeof(g), 0) <= 0) break;   // client is gone
        usleep(FRAME_US);
    }

    close(cli);
    close(listen_fd);
    return 0;
}

// Created by Bertan Kuzeyli - Linux version
