#ifndef MY_FT_SERVER_H
#define MY_FT_SERVER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <pthread.h>
#include <errno.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/statvfs.h>

// Constants
#define BUFFER_SIZE 1024
#define COMMAND_BUFFER_SIZE 8192  // Increased to avoid truncation
#define PATH_BUFFER_SIZE (BUFFER_SIZE * 2) // Ensures enough space for paths

// Global variables
extern volatile sig_atomic_t stop;  // Atomic variable to handle SIGINT
extern char ft_root_directory[BUFFER_SIZE];  // Root directory for files
extern pthread_mutex_t file_mutex;  // Mutex for synchronizing file access
// Prototipi delle funzioni
void error(const char *msg);  // Funzione di errore, stampa l'errore e termina il programma
void create_directory(const char *path);  // Crea una directory se non esiste già
void handle_sigint(int sig);  // Gestore per il segnale SIGINT (Ctrl+C)
void sanitize_path(char *path);  // Rimuove i doppi slash consecutivi da un percorso
void send_file(int client_sock, const char* file_path);  // Invia un file al client tramite socket
void list_files(int client_sock, const char* dir_path);  // Elenca i file in una directory e invia i risultati al client
void check_storage_space(const char *path, size_t file_size);  // Controlla lo spazio di archiviazione disponibile
void *handle_client(void *arg);  // Funzione eseguita da ogni thread per gestire un client


#endif //  MY_FT_SERVER_H
