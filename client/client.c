// Pong - Client (Linux / POSIX)
// Sends keyboard input to the server and draws the full game state it receives.
// The client sees the game too (two-way synchronization).
//
// Build:  gcc client.c -o client
// Run:    ./client   (the server must already be running)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <termios.h>
#include <signal.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

#define WIDTH     60
#define HEIGHT    20
#define RACKET_H  4
#define PORT      5000
#define SERVER_IP "127.0.0.1"

typedef struct {
    int32_t r1y, r2y;
    int32_t bx, by;
    int32_t s1, s2;
} GameState;

static struct termios orig_termios;
static int term_saved = 0;

static void restore_terminal(void) {
    if (term_saved) tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    printf("\033[?25h");
    printf("\033[%d;1H\n", HEIGHT + 4);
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
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN]  = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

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

    printf("\033[H");
    printf("  PONG      Left (W/S): %-3d      Right (W/S): %-3d\n", g->s1, g->s2);
    for (int y = 0; y < HEIGHT; y++) printf("%s\n", buf[y]);
    printf("  You are the right paddle (W/S).  Quit: q\n");
    fflush(stdout);
}

int main(void) {
    signal(SIGINT,  on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); return 1; }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port   = htons(PORT);
    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Invalid IP address\n"); return 1;
    }

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        fprintf(stderr, "Make sure the server is running first.\n");
        return 1;
    }

    int opt = 1;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    enable_raw_mode();
    printf("\033[2J\033[?25l");   // clear the screen + hide the cursor

    GameState g;
    while (1) {
        // Keyboard -> send to server (non-blocking read)
        char c;
        int quit = 0;
        while (read(STDIN_FILENO, &c, 1) == 1) {
            if (c == 'q' || c == 'Q') { quit = 1; break; }
            if (c == 'w' || c == 'W' || c == 's' || c == 'S')
                send(sock, &c, 1, 0);
        }
        if (quit) break;

        // Receive the full game state (this wait sets the frame pace) and draw it
        ssize_t r = recv(sock, &g, sizeof(g), MSG_WAITALL);
        if (r <= 0) break;   // server closed the connection
        render(&g);
    }

    close(sock);
    return 0;
}

// Created by Bertan Kuzeyli - Linux version
