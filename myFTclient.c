#include "myFTclient.h"
// Definizione delle variabili globali
volatile sig_atomic_t stop = 0;  // Inizializzazione della variabile stop
char dest_directory[BUFFER_SIZE]; // Definizione della variabile dest_directory


void error(const char *msg) {
    perror(msg); // stampa il messaggio di errore seguito dalla descrizione dell'errore
    exit(1); // esce dal programma con codice di errore
}

void handle_sigint(int sig) {
    stop = 1; // gestisce l'interruzione del programma segnalata da SIGINT
}

// Funzione ausiliaria per controllare se un percorso contiene '../'
int contains_dot_dot(const char *path) {
    return strstr(path, "../") != NULL; // restituisce 1 se trova '../' nel percorso, altrimenti 0
}

// Costruisce il percorso completo concatenando una directory e un nome file
char* construct_full_path(const char *dir, const char *filename) {
    char *full_path = malloc(strlen(dir) + strlen(filename) + 2); // alloca memoria per il percorso completo
    if (full_path == NULL) {
        error("ERROR allocating memory"); // gestisce l'errore se non riesce ad allocare memoria
    }
    sprintf(full_path, "%s/%s", dir, filename); // formatta il percorso completo
    return full_path; // restituisce il percorso completo
}

// Ottiene il nome del file da un percorso completo
char* get_filename_from_path(const char *path) {
    char *filename = strrchr(path, '/'); // trova l'ultima occorrenza di '/' nel percorso
    return filename ? filename + 1 : (char *)path; // restituisce il nome del file (senza '/')
}

// Controlla lo spazio disponibile sul disco per un dato percorso
void check_storage_space(const char *path, size_t file_size) {
    struct statvfs stat;
    if (statvfs(path, &stat) != 0) {
        error("ERROR getting filesystem statistics"); // gestisce l'errore se non riesce a ottenere le statistiche del filesystem
    }
    size_t free_space = stat.f_bsize * stat.f_bavail; // calcola lo spazio libero nel filesystem
    if (free_space < file_size) {
        fprintf(stderr, "ERROR: Spazio di archiviazione insufficiente\n"); // stampa un messaggio di errore se lo spazio è insufficiente
        exit(1); // esce dal programma con codice di errore
    }
}

// Invia un file al server tramite socket
void send_file(int sockfd, const char *local_path, const char *remote_path) {
    // Controlla se i percorsi contengono '../'
    if (contains_dot_dot(local_path) || (remote_path != NULL && contains_dot_dot(remote_path))) {
        perror("ERROR: Il percorso non deve contenere '../'");
        return;
    }

    int fd = open(local_path, O_RDONLY); // apre il file in lettura
    if (fd < 0) {
        perror("ERROR opening file"); // gestisce l'errore se non riesce ad aprire il file
        return;
    }

    struct stat file_stat;
    if (fstat(fd, &file_stat) < 0) {
        close(fd);
        error("ERROR getting file size"); // gestisce l'errore se non riesce a ottenere le informazioni sul file
    }
    check_storage_space(dest_directory, file_stat.st_size); // controlla lo spazio disponibile per il file

    char buffer[BUFFER_SIZE];
    memset(buffer, 0, sizeof(buffer)); // inizializza il buffer a zero

    snprintf(buffer, sizeof(buffer), "w%s", remote_path); // formatta il messaggio da inviare al server
    if (write(sockfd, buffer, strlen(buffer) + 1) < 0) {
        perror("ERROR writing to socket"); // gestisce l'errore se non riesce a scrivere sul socket
        close(fd);
        return;
    }

    int bytes = recv(sockfd, buffer, sizeof(buffer), 0);
    if (bytes < 0) {
        perror("ERROR receiving from socket"); // gestisce l'errore se non riesce a ricevere dati dal socket
        close(fd);
        return;
    }

    if (strstr(buffer, "OK") == NULL) {
        printf("Errore: Non è stata ricevuta la conferma attesa 'OK'\n");
        exit(1);
    }

    memset(buffer,0,strlen(buffer));

    int n;
    int total_bytes_sent = 0;
    while ((n = read(fd, buffer, BUFFER_SIZE)) > 0) {
        if (write(sockfd, buffer, n) != n) {
            perror("ERROR writing to socket"); // gestisce l'errore se non riesce a scrivere tutti i dati sul socket
            close(fd);
            return;
        }
       
        total_bytes_sent += n;
    }

    if (n < 0) {
        perror("ERROR reading from file"); // gestisce l'errore se non riesce a leggere dal file
    }

    close(fd);
    printf("File %s inviato con successo, Totale byte inviati: %d\n", local_path, total_bytes_sent); // stampa un messaggio di successo
}

// Riceve un file dal server tramite socket
void receive_file(int sockfd, const char *remote_path, const char *local_path) {
    char buffer[BUFFER_SIZE];
    snprintf(buffer, sizeof(buffer), "r%s", remote_path); // formatta il messaggio da inviare al server
    if (write(sockfd, buffer, strlen(buffer) + 1) < 0) {
        perror("ERROR writing to socket"); // gestisce l'errore se non riesce a scrivere sul socket
        return;
    }
    // Controlla se i percorsi contengono '../'
    if (contains_dot_dot(local_path) || (remote_path != NULL && contains_dot_dot(remote_path))) {
        perror("ERROR: Il percorso non deve contenere '../'");
        return;
    }

    bzero(buffer, BUFFER_SIZE); // azzera il buffer
    if (read(sockfd, buffer, BUFFER_SIZE) < 0) {
        perror("ERROR reading from socket"); // gestisce l'errore se non riesce a leggere dal socket
        return;
    }

    if (strcmp(buffer, "SUCCESS") != 0) {
        fprintf(stderr, "ERROR: Il server non è riuscito ad aprire il file\n");
        return;
    }

    int fd = open(local_path, O_WRONLY | O_CREAT | O_TRUNC, 0666); // apre il file in scrittura (crea o tronca se esiste)
    if (fd < 0) {
        perror("ERROR opening file"); // gestisce l'errore se non riesce ad aprire il file
        return;
    }
   
    int  total_bytes_received = 0;
    ssize_t n;
    while ((n = read(sockfd, buffer, BUFFER_SIZE)) > 0) {
        if (write(fd, buffer, n) != n) {
            perror("ERROR writing to file"); // gestisce l'errore se non riesce a scrivere sul file
            close(fd);
            return;
        }
        
        total_bytes_received += n;
    }

    if (n < 0) {
        perror("ERROR reading from socket"); // gestisce l'errore se non riesce a leggere dal socket
    }

    close(fd);
    printf("File %s ricevuto con successo, Totale byte ricevuti: %d\n", local_path, total_bytes_received); // stampa un messaggio di successo
}

// Richiede l'elenco dei file da parte del server tramite socket
void list_files(int sockfd, const char *remote_path) {
    char buffer[BUFFER_SIZE];
    snprintf(buffer, sizeof(buffer), "l%s", remote_path); // formatta il messaggio da inviare al server
    if (write(sockfd, buffer, strlen(buffer) + 1) < 0) {
        perror("ERROR writing to socket"); // gestisce l'errore se non riesce a scrivere sul socket
        return;
    }

    // Legge la risposta dal server
    bzero(buffer, BUFFER_SIZE); // azzera il buffer
    if (read(sockfd, buffer, BUFFER_SIZE) < 0) {
        perror("ERROR reading from socket"); // gestisce l'errore se non riesce a leggere dal socket
        return;
    }

    if (strncmp(buffer, "ERROR", 5) == 0) {
        fprintf(stderr, "Errore del server: %s\n", buffer); // stampa un messaggio di errore se riceve "ERROR" dal server
        return;
    }

    // Stampa i dati ricevuti
    do {
        printf("%s", buffer);
        bzero(buffer, BUFFER_SIZE); // azzera il buffer
    } while (read(sockfd, buffer, BUFFER_SIZE) > 0); // continua finché ci sono dati da leggere
}

// Gestisce il comando 'w' (write) per inviare un file al server
void handle_command_w(const char *server_address, int port, const char *local_path, const char *remote_path) {
    if (remote_path == NULL || strlen(remote_path) == 0) {
        remote_path = local_path; // se il percorso remoto non è specificato, usa quello locale
    }

    int sockfd = socket(AF_INET, SOCK_STREAM, 0); // crea un socket
    if (sockfd < 0) error("ERROR opening socket"); // gestisce l'errore se non riesce ad aprire il socket

    struct sockaddr_in serv_addr;
    bzero((char *)&serv_addr, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = inet_addr(server_address);
    serv_addr.sin_port = htons(port);

    if (connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("ERROR connecting"); // gestisce l'errore se non riesce a connettersi al server
        close(sockfd);
        return;
    }

    char *full_local_path = construct_full_path(dest_directory, local_path); // costruisce il percorso completo del file locale
    const char *full_remote_path = remote_path; // percorso remoto

    printf("Percorso completo file locale: %s\n", full_local_path); // stampa il percorso completo del file locale
    printf("Percorso completo file remoto: %s\n", full_remote_path); // stampa il percorso completo del file remoto

    send_file(sockfd, full_local_path, full_remote_path); // invia il file al server

    close(sockfd); // chiude il socket
    free(full_local_path); // libera la memoria allocata per il percorso completo del file locale
}

// Gestisce il comando 'r' (read) per ricevere un file dal server
void handle_command_r(const char *server_address, int port, const char *remote_path, const char *local_path) {
    if (local_path == NULL || strlen(local_path) == 0) {
        local_path = get_filename_from_path(remote_path); // se il percorso locale non è specificato, usa il nome del file remoto
    }

    int sockfd = socket(AF_INET, SOCK_STREAM, 0); // crea un socket
    if (sockfd < 0) error("ERROR opening socket"); // gestisce l'errore se non riesce ad aprire il socket

    struct sockaddr_in serv_addr;
    bzero((char *)&serv_addr, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = inet_addr(server_address);
    serv_addr.sin_port = htons(port);

    if (connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("ERROR connecting"); // gestisce l'errore se non riesce a connettersi al server
        close(sockfd);
        return;
    }

    const char *full_remote_path = remote_path; // percorso remoto
    char *full_local_path = construct_full_path(dest_directory, local_path); // costruisce il percorso completo del file locale

    printf("Percorso completo file remoto: %s\n", full_remote_path); // stampa il percorso completo del file remoto
    printf("Percorso completo file locale: %s\n", full_local_path); // stampa il percorso completo del file locale

    receive_file(sockfd, full_remote_path, full_local_path); // riceve il file dal server

    close(sockfd); // chiude il socket
    free(full_local_path); // libera la memoria allocata per il percorso completo del file locale
}

// Gestisce i comandi dell'utente interattivo
void handle_commands(const char *server_address, int port) {
    signal(SIGINT, handle_sigint); // imposta il gestore per il segnale SIGINT

    while (!stop) {
        printf("Inserisci il comando (r/w/l) e il percorso del file [-o nome_file_di_output]: ");
        char command_line[BUFFER_SIZE];
        if (fgets(command_line, sizeof(command_line), stdin) == NULL) {
            error("ERROR reading command"); // gestisce l'errore se non riesce a leggere il comando dall'input
        }

        char mode;
        char file_path[BUFFER_SIZE];
        char output_filename[BUFFER_SIZE] = "";
        int num_args = sscanf(command_line, "%c %s -o %s", &mode, file_path, output_filename);

        if (num_args < 2) {
            fprintf(stderr, "Formato del comando non valido\n"); // stampa un messaggio di errore se il formato del comando è invalido
            continue;
        }

        int sockfd = socket(AF_INET, SOCK_STREAM, 0); // crea un socket
        if (sockfd < 0) error("ERROR opening socket"); // gestisce l'errore se non riesce ad aprire il socket

        struct sockaddr_in serv_addr;
        bzero((char *)&serv_addr, sizeof(serv_addr));
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_addr.s_addr = inet_addr(server_address);
        serv_addr.sin_port = htons(port);

        if (connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
            perror("ERROR connecting"); // gestisce l'errore se non riesce a connettersi al server
            close(sockfd);
            continue;
        }

        switch (mode) {
            case 'w':
                handle_command_w(server_address, port, file_path, (num_args == 3) ? output_filename : NULL); // gestisce il comando 'w'
                break;
            case 'r':
                handle_command_r(server_address, port, file_path, (num_args == 3) ? output_filename : NULL); // gestisce il comando 'r'
                break;
            case 'l':
                list_files(sockfd, file_path); // gestisce il comando 'l'
                break;
            default:
                fprintf(stderr, "Modo non valido\n"); // stampa un messaggio di errore se il modo è invalido
                break;
        }

        close(sockfd); // chiude il socket
    }
}

// Funzione principale
int main(int argc, char *argv[]) {
    if (argc < 5) {
        fprintf(stderr, "Uso: %s -a indirizzo_server -p porta\n", argv[0]); // stampa un messaggio se gli argomenti non sono sufficienti
        exit(1); // esce dal programma con codice di errore
    }

    char *server_address = NULL;
    int port = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0) {
            server_address = argv[++i]; // imposta l'indirizzo del server
        } else if (strcmp(argv[i], "-p") == 0) {
            port = atoi(argv[++i]); // imposta la porta
        }
    }

    if (!server_address || !port) {
        fprintf(stderr, "Argomenti non validi\n"); // stampa un messaggio se gli argomenti sono invalidi
        exit(1); // esce dal programma con codice di errore
    }

    printf("Inserisci la directory di destinazione: ");
    if (fgets(dest_directory, sizeof(dest_directory), stdin) == NULL) {
        error("ERROR reading destination directory"); // gestisce l'errore se non riesce a leggere la directory di destinazione
    }
    dest_directory[strcspn(dest_directory, "\n")] = 0; // rimuove il carattere newline dall'input

    printf("Directory di destinazione impostata a: %s\n", dest_directory); // stampa la directory di destinazione impostata

    handle_commands(server_address, port); // gestisce i comandi dell'utente

    return 0; // termina il programma con successo
}
