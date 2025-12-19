# HW2 - File Transfer Client/Server (C, POSIX)

This project implements a simple file transfer system with a TCP server and a TCP client written in C for POSIX systems (Linux/macOS). It supports:
- Upload (client -> server)
- Download (server -> client)
- Remote directory listing (server -> client)

The implementation uses a very small custom protocol based on a single-letter command followed by a NUL-terminated path string, and raw file bytes for data transfer.

## Repository Structure
- myFTserver.c / myFTserver.h: Multithreaded TCP server implementation and interface
- myFTclient.c / myFTclient.h: Interactive TCP client implementation and interface
- Relazione HW2.pdf: Original course report (Italian)
- README.md: This file

## Build (POSIX)
The code uses POSIX APIs (unistd, arpa/inet), pthreads, and statvfs, and thus targets Linux/macOS.

- Server:
  ```sh
  gcc -Wall -Wextra -O2 -pthread -o myFTserver myFTserver.c
  ```
- Client:
  ```sh
  gcc -Wall -Wextra -O2 -o myFTclient myFTclient.c
  ```

Notes:
- On macOS, the same commands apply. If needed, install Command Line Tools (xcode-select --install).
- Windows is not supported without significant porting (pthreads, POSIX sockets, statvfs, popen, etc.).

## Runtime Overview
- Server binds to a specific IPv4 address and port, and serves a configured root directory.
- Each new client connection is handled in a dedicated thread (detach mode).
- Client starts in interactive mode, asking for a local destination directory and then reading commands from stdin.

### Server CLI
```
myFTserver -a <bind_address> -p <port> -d <server_root_dir>
```
- -a: IPv4 address to bind to (e.g., 127.0.0.1)
- -p: TCP port to listen on (e.g., 5000)
- -d: Root directory for server-side files (upload destination and listing root)

Example:
```sh
./myFTserver -a 127.0.0.1 -p 5000 -d /tmp/ft_root
```
Stop with Ctrl+C (SIGINT). The server sets a stop flag and exits the accept loop cleanly.

### Client CLI
```
myFTclient -a <server_ip> -p <port>
```
Example:
```sh
./myFTclient -a 127.0.0.1 -p 5000
```
On start, the client prompts:
```
Inserisci la directory di destinazione:
```
Provide a local directory path (used to resolve local file paths for uploads and as the base for downloads). Then, the client enters an interactive loop:
```
Inserisci il comando (r/w/l) e il percorso del file [-o nome_file_di_output]:
```
- r: Download (read) from server
- w: Upload (write) to server
- l: List remote directory on server

Examples:
- Upload local file local/file.txt to server at remote/path/file.txt:
  ```
  w local/file.txt -o remote/path/file.txt
  ```
  If -o is omitted, the remote path defaults to the provided local path string.
- Download remote/path/file.txt to local dest_directory/file.txt:
  ```
  r remote/path/file.txt
  ```
  To name the local file explicitly:
  ```
  r remote/path/file.txt -o custom_local_name.txt
  ```
- List directory remote/path on the server:
  ```
  l remote/path
  ```

Note: For l (list), the client issues the request over a single connection and prints the streaming output. For r/w, helper functions open their own connections internally to perform the transfer.

## Protocol (as implemented)
The control message is a single-character command immediately followed by a NUL-terminated path string. There is no length prefix.

- Command letters:
  - 'w' upload
  - 'r' download
  - 'l' list

- Upload (client -> server):
  1) Client sends: "w" + remote_path + '\0' (sent with length strlen(remote_path)+2).
  2) Server validates and responds:
     - "OK" (without explicit NUL terminator; sent using send with strlen("OK")) if ready to receive.
       Then the client streams raw file bytes until EOF and closes the socket.
     - If the remote file already exists, the server closes the connection without sending OK.
  3) Server writes received bytes to the new file and closes the connection.

- Download (server -> client):
  1) Client sends: "r" + remote_path + '\0'.
  2) Server tries to open the file and responds with either:
     - "SUCCESS" (as a C string; includes trailing NUL because it's sent using sizeof on a string literal array), then immediately streams the raw file bytes until EOF.
     - "ERROR" (as a C string; includes trailing NUL) if the file cannot be opened.
  3) Client checks the initial control token; on SUCCESS it writes all subsequent bytes to the destination file until the socket closes.

- List (server -> client):
  1) Client sends: "l" + remote_path + '\0'.
  2) Server runs: `ls -la <server_root>/<remote_path>` via popen and streams the output back over the socket. On errors (nonexistent path, overflow, popen failure, etc.), it sends a string beginning with "ERROR:".

Important details:
- Control tokens (OK, SUCCESS, ERROR) are short strings at the start of a connection and rely on read() boundaries; there is a short usleep(1000) on the server before file data to reduce coalescing with the SUCCESS token.
- There are no size headers for files; EOF indicates end-of-file. Client/server read in loops until read() returns 0.
- Paths are interpreted relative to the configured server root for r/w/l.

## Constants and Limits
From headers:
- BUFFER_SIZE = 1024 (socket/file buffer, both client and server)
- COMMAND_BUFFER_SIZE = 8192 (server; path building)
- PATH_BUFFER_SIZE = 2048 (server; derived from BUFFER_SIZE)

Implications:
- Commands/paths longer than buffers will be rejected or truncated; the server checks snprintf bounds.
- Transfer chunk size is 1 KiB.

## Behavior and Constraints
- Server root directory (-d): The server only reads/writes under the provided directory.
- Directory creation (upload): Intermediate directories for the destination path are created (mkdir -p behavior emulated with a single-level create guarded by a mutex).
- Overwrite prevention: If an upload targets an existing file, the server refuses it (no OK).
- Path validation:
  - Client rejects any path containing "../" (contains_dot_dot) before sending requests.
  - Server sanitizes only duplicate slashes (// -> /) and relies on the configured root; it does not explicitly reject ".." segments.
- Concurrency: The server sets the listening socket to non-blocking in the accept loop to periodically check the stop flag, accepts new connections, and spawns a detached pthread per client.
- File access synchronization: A global pthread mutex protects file open/read/write on the server to avoid concurrent file access races.
- Listing implementation: Uses the system command `ls -la` through popen; output is raw text as produced by ls.
- Storage checks: statvfs helpers exist on both sides. Client uses free space of the local destination directory even for uploads (conservative check of local disk). Server-side storage check helper is present but not invoked in the upload path.
- Signals: Ctrl+C (SIGINT) sets a stop flag on both server and client loops.

## Example Sessions
Start server:
```sh
mkdir -p /tmp/ft_root
./myFTserver -a 127.0.0.1 -p 5000 -d /tmp/ft_root
```
Start client and set destination directory:
```sh
./myFTclient -a 127.0.0.1 -p 5000
Inserisci la directory di destinazione: /home/user/ft_dest
```
Upload a file (creates remote subdirs if needed, refuses overwrite):
```
w docs/report.pdf -o uploads/report.pdf
```
Download a file (default local name = remote basename if -o omitted):
```
r uploads/report.pdf -o report_copy.pdf
```
List a remote directory:
```
l uploads
```

Sample server logs (stdout):
```
Server in ascolto su 127.0.0.1:5000
Comando ricevuto: w
Percorso del file ricevuto: /tmp/ft_root/uploads/report.pdf
File /tmp/ft_root/uploads/report.pdf scritto con successo, Totale byte ricevuti: 12345
Comando ricevuto: r
Percorso del file ricevuto: /tmp/ft_root/uploads/report.pdf
File /tmp/ft_root/uploads/report.pdf letto con successo, Totale byte inviati: 12345
Comando ricevuto: l
Percorso del file ricevuto: /tmp/ft_root/uploads
```

## Error Handling
- Network and I/O errors are reported via perror() or explicit messages.
- Upload confirmation: Client expects an "OK"; if not received, it aborts with an error message.
- Download confirmation: Client expects "SUCCESS"; otherwise it prints "ERROR: Il server non è riuscito ad aprire il file" and exits path.
- Listing: Any server-side error is returned as text beginning with "ERROR:"; the client prints it and stops.

## Limitations and Notes
- No authentication, authorization, or encryption (plain TCP). Use on trusted networks only.
- No integrity checking or resume; transfers are whole-file only.
- No explicit file size negotiation; EOF is used to delimit file data.
- Control-token and data framing are simplistic; correctness relies on short control messages and read boundaries.
- Windows support is not provided due to POSIX and pthread dependencies.

## Code Pointers
- Server entry point: main() in myFTserver.c
  - Per-connection handler: handle_client()
  - File send: send_file()
  - List: list_files()
  - Helpers: create_directory(), sanitize_path(), handle_sigint()
- Client entry point: main() in myFTclient.c
  - Interactive loop: handle_commands()
  - Upload: handle_command_w() -> send_file()
  - Download: handle_command_r() -> receive_file()
  - List: list_files()
  - Helpers: contains_dot_dot(), construct_full_path(), get_filename_from_path(), check_storage_space()

## Security Considerations
- The server does not canonicalize or reject ".." segments; clients must not send such paths. For hardening, add server-side validation to reject traversal attempts and use openat() with O_NOFOLLOW if needed.
- The listing uses an external command (ls) via popen; remote path is interpolated unescaped. Avoid untrusted input or replace with a readdir()-based implementation.
- Ensure the server root (-d) is a dedicated directory with appropriate permissions.

## License / Usage
This code is provided for educational purposes in the Operating Systems 2 course. Ensure compliance with your institution's policies if reusing or modifying the code.