#ifndef MY_FT_CLIENT_H
#define MY_FT_CLIENT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#define BUFFER_SIZE 1024
#define SLEEP_INTERVAL_US 100000 // intervallo di sleep di 100 ms (da regolare se necessario)


// Funzione di errore, stampa l'errore e termina il programma
void error(const char *msg);

// Gestore per il segnale SIGINT (Ctrl+C)
void handle_sigint(int sig);

// Controlla se il percorso contiene "..", che potrebbe essere usato per attacchi di traversing directory
int contains_dot_dot(const char *path);

// Costruisce il percorso completo concatenando la directory e il nome del file
char* construct_full_path(const char *dir, const char *filename);

// Estrae il nome del file da un percorso specificato
char* get_filename_from_path(const char *path);

// Controlla lo spazio di archiviazione disponibile e lo confronta con la dimensione del file richiesta
void check_storage_space(const char *path, size_t file_size);

// Invia un file dal client al server
void send_file(int sockfd, const char *local_path, const char *remote_path);

// Riceve un file dal server al client
void receive_file(int sockfd, const char *remote_path, const char *local_path);

// Elenca i file in una directory specificata sul server
void list_files(int sockfd, const char *remote_path);

// Gestisce il comando 'w' (write/upload), caricando un file sul server
void handle_command_w(const char *server_address, int port, const char *local_path, const char *remote_path);

// Gestisce il comando 'r' (read/download), scaricando un file dal server
void handle_command_r(const char *server_address, int port, const char *remote_path, const char *local_path);

// Gestisce i vari comandi connettendosi al server ed eseguendo la funzione appropriata
void handle_commands(const char *server_address, int port);


extern volatile sig_atomic_t stop;  // Variabile volatile per gestire l'interruzione del programma
extern char dest_directory[BUFFER_SIZE]; // Directory di destinazione per il trasferimento dei file

#endif // MY_FT_CLIENT_H
