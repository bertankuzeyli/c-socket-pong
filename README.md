# c-socket-pong

Two-player Pong in the terminal, written in C with plain POSIX sockets. No ncurses or other libraries, just gcc and Linux.

One player runs the server, the other runs the client. The server handles the ball, collisions and score, and sends the game state to the client every frame.

## Build

```bash
gcc server/server.c -o server/server
gcc client/client.c -o client/client
```

There is also a `CMakeLists.txt` in each folder if you prefer CMake.

## Run

Start the server first, then the client in a second terminal:

```bash
./server/server
./client/client
```

The client connects to `127.0.0.1:5000`. To play from two computers, change `SERVER_IP` in `client/client.c` to the server's address and rebuild.

## Controls

| Key | Action |
| --- | --- |
| `W` | up |
| `S` | down |
| `Q` | quit |

The server player is on the left, the client player is on the right. There is no score limit, so play until someone quits.

## How it works

- The client only sends key presses. Everything else is decided on the server.
- The game state is a small fixed-size struct. The client reads it with `MSG_WAITALL` so it never draws half a frame.
- `termios` raw mode is used for the keyboard and ANSI escape codes for drawing.
