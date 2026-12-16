# Simple Chat Server

A lightweight terminal-based chat server.

## Build and Run

Build the `chat` project (see [docs/building.md](../../docs/building.md)) and run it:

```bash
# Uses the default port (9090)
build/linux-gcc/bin/Release/chat

# Uses port 8080 (Windows: build\windows\bin\Release\chat.exe 8080)
build/linux-gcc/bin/Release/chat 8080
```

Press **Enter** in the server terminal to stop it.

## Connect

Using **netcat (`nc`)** — on Windows use `ncat` (Nmap), `telnet` or PuTTY in *Raw* mode:

```bash
nc <server-ip-address> <port>
```

Examples:

```bash
# Local machine
nc localhost 9090

# Remote machine
nc 192.168.1.100 9090
```

## Chat Commands

- Type a message and press **Enter** to send it.
- List all available commands
  ```text
  /help
  ```
- Change your display name with:
  ```text
  /name <your_name>
  ```
- Disconnect from the server
  ```text
  /quit
  ```
- Press **Ctrl+C** or **/quit** to disconnect.

## Screenshot

![Screenshot description](../../.images/chat.png)

## Notes

- The default server port is **9090**.
- If clients connect from another machine, ensure the selected port is allowed through the server's firewall.