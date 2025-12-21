<div align="center">

# 📁 myFT - File Transfer System

### A lightweight, multi-threaded TCP file transfer solution

[![C](https://img.shields.io/badge/C-00599C?style=for-the-badge&logo=c&logoColor=white)](https://en.wikipedia.org/wiki/C_(programming_language))
[![Linux](https://img.shields.io/badge/Linux-FCC624?style=for-the-badge&logo=linux&logoColor=black)](https://www.linux.org/)
[![POSIX](https://img.shields.io/badge/POSIX-Compliant-blue?style=for-the-badge)](https://en.wikipedia.org/wiki/POSIX)
[![License](https://img.shields.io/badge/License-Educational-green?style=for-the-badge)](LICENSE)

*Developed for Operating Systems 2 Course - Homework 2*

[Features](#-features) •
[Quick Start](#-quick-start) •
[Usage](#-usage) •
[Protocol](#-protocol) •
[Architecture](#-architecture)

</div>

---

## 🎯 Overview

**myFT** is a client-server file transfer system written in pure C using POSIX sockets and pthreads. It provides a simple yet robust solution for transferring files over TCP networks with support for concurrent client connections.

```
┌─────────────────┐         TCP/IP          ┌─────────────────┐
│   myFTclient    │◄──────────────────────►│   myFTserver    │
│                 │                         │                 │
│  📤 Upload      │                         │  🔄 Multi-thread│
│  📥 Download    │                         │  🔒 Mutex sync  │
│  📂 List files  │                         │  📁 File I/O    │
└─────────────────┘                         └─────────────────┘
```

---

## ✨ Features

<table>
<tr>
<td width="50%">

### 🖥️ Server
- 🔄 **Multi-threaded** - One thread per client connection
- 🔒 **Thread-safe** - Mutex-protected file operations
- ⚡ **Non-blocking** - Graceful shutdown support
- 📁 **Auto-create** - Creates directories on demand

</td>
<td width="50%">

### 💻 Client
- 🖱️ **Interactive** - User-friendly command interface
- 📤 **Upload** - Send files to server
- 📥 **Download** - Retrieve files from server
- 📋 **List** - Browse remote directories

</td>
</tr>
</table>

### 🛡️ Security Features

| Feature | Description |
|---------|-------------|
| 🚫 Path Traversal Protection | Blocks `../` patterns to prevent directory escape attacks |
| 🧹 Path Sanitization | Removes duplicate slashes from paths |
| 📄 Overwrite Prevention | Server refuses to overwrite existing files |
| 💾 Storage Validation | Checks available disk space before transfers |

---

## 📦 Prerequisites

- **GCC** compiler
- **POSIX-compliant OS** (Linux/macOS)
- **pthread** library
- **Make** (optional, for build automation)

---

## 🔨 Quick Start

### 1️⃣ Build

```bash
# Clone the repository
git clone <repository-url>
cd myFT

# Compile server
gcc -Wall -Wextra -O2 -pthread -o myFTserver myFTserver.c

# Compile client
gcc -Wall -Wextra -O2 -o myFTclient myFTclient.c
```

### 2️⃣ Start Server

```bash
./myFTserver -a 127.0.0.1 -p 5000 -d ./server_files
```

### 3️⃣ Connect Client

```bash
./myFTclient -a 127.0.0.1 -p 5000
```

---

## 🚀 Usage

### Server

```
myFTserver -a <address> -p <port> -d <root_directory>
```

| Flag | Description | Example |
|------|-------------|---------|
| `-a` | IPv4 address to bind | `127.0.0.1` |
| `-p` | TCP port to listen on | `5000` |
| `-d` | Root directory for files | `/tmp/ft_root` |

**Stop server:** Press `Ctrl+C` for graceful shutdown

### Client

```
myFTclient -a <server_ip> -p <port>
```

On startup, you'll be prompted for a **destination directory**:

```
Inserisci la directory di destinazione: /home/user/downloads
```

### Commands

Once connected, use these commands interactively:

| Cmd | Syntax | Description |
|-----|--------|-------------|
| `w` | `w <local_file> [-o <remote_name>]` | 📤 Upload file to server |
| `r` | `r <remote_file> [-o <local_name>]` | 📥 Download file from server |
| `l` | `l <remote_directory>` | 📂 List remote directory |

---

## 📝 Examples

### Complete Session

```bash
# Terminal 1 - Start Server
$ mkdir -p /tmp/ft_root
$ ./myFTserver -a 127.0.0.1 -p 5000 -d /tmp/ft_root
Server in ascolto su 127.0.0.1:5000
```

```bash
# Terminal 2 - Client Session
$ ./myFTclient -a 127.0.0.1 -p 5000
Inserisci la directory di destinazione: ./my_files
Directory di destinazione impostata a: ./my_files

# Upload a file
> w report.pdf -o docs/report.pdf
File report.pdf inviato con successo, Totale byte inviati: 15234

# List remote directory
> l docs
-rw-r--r-- 1 user user 15234 Dec 21 10:00 report.pdf

# Download a file
> r docs/report.pdf -o backup.pdf
File backup.pdf ricevuto con successo, Totale byte ricevuti: 15234
```

### Server Logs

```
Comando ricevuto: w
Percorso del file ricevuto: /tmp/ft_root/docs/report.pdf
File /tmp/ft_root/docs/report.pdf scritto con successo, Totale byte ricevuti: 15234

Comando ricevuto: l
Percorso del file ricevuto: /tmp/ft_root/docs

Comando ricevuto: r
Percorso del file ricevuto: /tmp/ft_root/docs/report.pdf
File /tmp/ft_root/docs/report.pdf letto con successo, Totale byte inviati: 15234
```

---

## 📡 Protocol

The protocol uses a simple command-based structure:

```
┌─────────┬─────────────────────────────────┬──────┐
│ Command │           Path                  │ NULL │
│ (1 byte)│        (variable)               │ (\0) │
└─────────┴─────────────────────────────────┴──────┘
```

### Command Flow

<details>
<summary><b>📤 Upload (w)</b></summary>

```
Client                          Server
  │                               │
  │──── w + path + \0 ──────────►│
  │                               │ (create file)
  │◄──────── "OK" ───────────────│
  │                               │
  │──── [file bytes...] ────────►│
  │                               │ (write to disk)
  │──── [close connection] ─────►│
  │                               │
```
</details>

<details>
<summary><b>📥 Download (r)</b></summary>

```
Client                          Server
  │                               │
  │──── r + path + \0 ──────────►│
  │                               │ (open file)
  │◄──────── "SUCCESS" ──────────│
  │                               │
  │◄──── [file bytes...] ────────│
  │                               │
  │◄──── [close connection] ─────│
  │                               │
```
</details>

<details>
<summary><b>📂 List (l)</b></summary>

```
Client                          Server
  │                               │
  │──── l + path + \0 ──────────►│
  │                               │ (run ls -la)
  │◄──── [directory listing] ────│
  │                               │
  │◄──── [close connection] ─────│
  │                               │
```
</details>

---

## 🏗️ Architecture

### Project Structure

```
myFT/
├── myFTserver.c    # Server implementation
├── myFTserver.h    # Server header/interface
├── myFTclient.c    # Client implementation
├── myFTclient.h    # Client header/interface
└── README.md       # Documentation
```

### Key Components

```c
// Server
main()              // Entry point, socket setup, accept loop
├── handle_client() // Per-thread client handler
├── send_file()     // Stream file to client
├── list_files()    // Execute ls -la via popen
└── create_directory() // Mkdir with mutex lock

// Client  
main()              // Entry point, connect to server
├── handle_commands()   // Interactive command loop
├── handle_command_w()  // Upload handler
│   └── send_file()     // Stream file to server
├── handle_command_r()  // Download handler
│   └── receive_file()  // Receive file stream
└── list_files()        // Request directory listing
```

### Constants

| Constant | Value | Usage |
|----------|-------|-------|
| `BUFFER_SIZE` | 1024 | Socket/file I/O buffer |
| `COMMAND_BUFFER_SIZE` | 8192 | Path building (server) |
| `PATH_BUFFER_SIZE` | 2048 | Full path construction |

---

## ⚠️ Limitations

| Limitation | Description |
|------------|-------------|
| No Encryption | Plain TCP - use on trusted networks only |
| No Authentication | Anyone with access can connect |
| No Resume | No support for resuming interrupted transfers |
| No Windows | Requires POSIX-compliant system |

---

## 🔒 Security Notes

> ⚠️ **This is an educational project.** For production use, consider:
> - Adding TLS encryption
> - Implementing authentication
> - Hardening path validation
> - Replacing `popen(ls)` with `readdir()`

---

## 👨‍💻 Author

**Matricola:** 2086047

Developed for **Operating Systems 2** - Sapienza Università di Roma

---

## 📄 License

This code is provided for **educational purposes** in the Operating Systems 2 course.

---

<div align="center">

Made with ❤️ and `C`

**[⬆ Back to top](#-myft---file-transfer-system)**

</div>
