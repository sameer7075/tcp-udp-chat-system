# TCP and UDP Chat System

A solo university project for Computer Networks at FAST-NUCES that demonstrates two socket-based chat implementations in C: one over TCP on port 8080 and one over UDP on port 8081. The TCP side focuses on authenticated private communication and file transfer, while the UDP side focuses on lightweight broadcast-style messaging and presence updates.

## Project Overview

This project contains two separate client-server chat applications built with POSIX sockets and `select()` for handling multiple inputs.

The TCP implementation provides:

- Username/password authentication against a small built-in user list in the server
- Multi-client support, limited to 10 connected clients
- Private messaging with the `/msg` command
- File transfer using Base64 encoding through the `/file` command
- Message history storage for the last 100 private messages
- Connection and disconnection logging with timestamps
- Command-based interaction with `/help` and `/exit`

The UDP implementation provides:

- Join and leave notifications
- Broadcast chat messages
- User status updates with `online`, `away`, and `busy`
- Multi-client support, limited to 10 tracked clients
- Command-based interaction with `/help` and `/exit`

## Protocol Design

### TCP

The TCP version uses a persistent connection on port 8080. The server accepts a client socket, reads a username and password, and validates them against the hardcoded user table in `tcpserver.c`. Once authenticated, the client can send private messages, request history, and initiate file transfer.

TCP is used here for features that benefit from reliability and ordered delivery, especially authentication, private messages, and file transfer. The file transfer flow sends a header describing the sender, filename, original file size, and Base64-encoded payload size before streaming the encoded data.

### UDP

The UDP version uses datagrams on port 8081. Clients announce themselves with a `JOIN` message and then send text commands for broadcast, status updates, and exit notifications. The server keeps a small in-memory list of client addresses and their status values.

UDP is used here for simple, low-overhead broadcast communication and presence updates. The sender must be marked `online` before broadcasting, while the server sends messages to the clients it is tracking.

## Features and Commands

### TCP commands

- `/msg <user> <text>`: Send a private message to another connected user.
- `/file <user> <path>`: Send a file to another connected user. The client Base64-encodes the file before sending it.
- `/history`: Request recent private-message history relevant to the current user. The server stores up to the last 100 messages and returns the most recent relevant entries.
- `/help`: Show the available TCP commands.
- `/exit`: Disconnect from the server.

### UDP commands

- `/broadcast <text>`: Send a broadcast message to all tracked clients that are currently `online`.
- `/status <online/away/busy>`: Update your presence state.
- `/help`: Show the available UDP commands.
- `/exit`: Leave the chat.

### Implemented behavior notes

- TCP authentication is based on a fixed list of usernames and passwords compiled into the server.
- TCP private messages are only delivered to users currently connected to the server.
- TCP file transfer is Base64-based and writes the received file to disk using the original filename.
- UDP status changes are stored per client address and affect whether the client can broadcast.
- There is no separate database or persistent storage; all state is kept in memory while the server is running.

## Project Structure

- `tcpserver.c` - TCP server for authentication, private messaging, file forwarding, and history.
- `tcpclient.c` - TCP client for login, private chat, history retrieval, and file sending/receiving.
- `udpserver.c` - UDP server for join/leave notifications, broadcast messages, and status tracking.
- `udpclient.c` - UDP client for broadcast chat, status updates, and exit handling.
- `base64.h` - Header-only Base64 encoder/decoder used by the TCP file transfer path.

## How to Compile and Run

This code uses POSIX networking APIs, so it is intended for Linux, WSL, or another Unix-like environment with GCC.

### Compile

```bash
gcc -o tcpserver tcpserver.c
gcc -o tcpclient tcpclient.c
gcc -o udpserver udpserver.c
gcc -o udpclient udpclient.c
```

### Run TCP chat

1. Start the TCP server:

```bash
./tcpserver
```

2. Start one or more TCP clients in separate terminals:

```bash
./tcpclient
```

3. Log in with one of the hardcoded username/password pairs defined in `tcpserver.c`.

### Run UDP chat

1. Start the UDP server:

```bash
./udpserver
```

2. Start one or more UDP clients in separate terminals:

```bash
./udpclient
```

3. Enter a username when prompted, then use `/broadcast`, `/status`, or `/exit`.

## Testing

The project was manually tested by running multiple clients and observing traffic with Wireshark.

- TCP was checked for reliable delivery of authentication, private messages, and file-transfer payloads.
- UDP was checked for fast broadcast delivery and status/join/leave datagrams.
- File transfer was verified by sending a local file through the TCP client and confirming that the receiver reconstructed it from the Base64 payload.

No automated test suite is included in the repository.

## Course Context

This project was built solo for a Computer Networks course at FAST-NUCES. It was designed to demonstrate practical socket programming, protocol tradeoffs, and client-server communication patterns using both TCP and UDP in one codebase.
