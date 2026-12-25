# C Socket Pong

A two-player Pong game that runs in the Linux terminal. It is written in C and uses POSIX sockets to connect the two players, with no external libraries.

```
  PONG      Left (W/S): 0        Right (W/S): 1
============================================================
|                                                          |
|                                                          |
|                                                          |
|                                                          |
|#                                                         |
|#                                                         |
|#                                                         |
|#                                                         |
|                                                          |
|                                                          |
|                                                         #|
|                                                         #|
|                                                         #|
|                                                   O     #|
|                                                          |
|                                                          |
|                                                          |
|                                                          |
============================================================
  Quit: q
```

## Requirements

- Linux
- GCC
- CMake 3.15 or newer (optional)

## Getting started

Clone the repository and build both programs:

```bash
git clone https://github.com/bertankuzeyli/c-socket-pong.git
cd c-socket-pong
gcc server/server.c -o server/server
gcc client/client.c -o client/client
```

Start the server:

```bash
./server/server
```

Then open a second terminal in the same folder and start the client:

```bash
./client/client
```

The game begins as soon as the client connects.

### Building with CMake

```bash
cmake -S server -B server/build && cmake --build server/build
cmake -S client -B client/build && cmake --build client/build
```

The programs are then at `server/build/server` and `client/build/client`.

## Controls

The server player has the left paddle and the client player has the right one. Both use the same keys:

| Key | Action |
| --- | --- |
| `W` | Move up |
| `S` | Move down |
| `Q` | Quit |

There is no score limit. The game ends when one of the players quits.

## Playing on two computers

By default the client connects to `127.0.0.1` on port `5000`. To play over a local network, set `SERVER_IP` in `client/client.c` to the IP address of the computer running the server, then build the client again. Port `5000` must be open on the server's firewall.

## How it works

The server runs the whole game: ball movement, collisions and score. The client sends its key presses to the server and draws whatever state it gets back.

The state is sent about 33 times per second as a fixed-size struct over TCP. The client waits until the full struct has arrived before drawing, so it never shows a partial update.

Keyboard input is read with `termios` in raw mode, and the screen is drawn with ANSI escape codes.

## Project structure

```
server/server.c   game logic, left player
client/client.c   input and drawing, right player
```
