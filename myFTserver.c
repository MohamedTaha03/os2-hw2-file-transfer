#include "myFTserver.h"
volatile sig_atomic_t stop = 0;
char ft_root_directory[BUFFER_SIZE];
pthread_mutex_t file_mutex = PTHREAD_MUTEX_INITIALIZER;
// Funzione di errore, stampa l'errore e termina il programma
void error(const char *msg) {
    perror(msg);
    exit(1);
}

// Crea una directory se non esiste già
void create_directory(const char *path) {
    pthread_mutex_lock(&file_mutex);  // Lock per evitare creazioni concorrenti
    if (mkdir(path, 0777) == -1 && errno != EEXIST) {
        pthread_mutex_unlock(&file_mutex);
        error("Failed to create directory");
    }
    pthread_mutex_unlock(&file_mutex);  // Unlock dopo la creazione
}

// Gestore per SIGINT (Ctrl+C)
void handle_sigint(int sig) {
    stop = 1;
}

// Rimuove i doppi slash consecutivi da un percorso
void sanitize_path(char *path) {
    char *src = path, *dst = path;
    while (*src) {
        *dst = *src++;
        if (*dst == '/') {
            while (*src == '/') {
                src++;
            }
        }
        dst++;
    }
    *dst = '\0';
}

// Invia un file al client tramite socket
void send_file(int client_sock, const char* file_path) {
    char full_path[PATH_BUFFER_SIZE];
    
    // Costruisce il percorso completo del file
    snprintf(full_path, sizeof(full_path), "%s/%s", ft_root_directory, file_path);

    pthread_mutex_lock(&file_mutex); // Blocca l'accesso al file con un mutex

    // Apre il file in sola lettura

    int fd = open(full_path, O_RDONLY);
    if (fd < 0) {
        perror("ERROR opening file");  // Stampa un messaggio di errore se non riesce ad aprire il file
        char error_msg[] = "ERROR";
        write(client_sock, error_msg, sizeof(error_msg)); // Invia un messaggio di errore al client
        pthread_mutex_unlock(&file_mutex); // Sblocca il mutex dopo il fallimento
        return;
    }

    char success_msg[] = "SUCCESS";
    write(client_sock, success_msg, sizeof(success_msg)); // Invia un messaggio di successo al client

    // Logica di lettura e invio del file al client
    char file_buffer[BUFFER_SIZE];
    ssize_t n;
    int total_bytes_sent = 0;
    usleep(1000); 
    while ((n = read(fd, file_buffer, BUFFER_SIZE)) > 0) {
        if (write(client_sock, file_buffer, n) < 0) {
            perror("ERROR writing to socket"); // Stampa un messaggio di errore se non riesce a scrivere sul socket
            close(fd);
            pthread_mutex_unlock(&file_mutex); // Sblocca il mutex in caso di errore
            return;
        }
        total_bytes_sent += n;
    }
    close(fd); // Chiude il file dopo aver completato la lettura
    pthread_mutex_unlock(&file_mutex); // Sblocca il mutex dopo la lettura e l'invio completati
    printf("File %s letto con successo, Totale byte inviati: %d\n", full_path, total_bytes_sent);
}
void list_files(int client_sock, const char* dir_path) {
    char full_path[PATH_BUFFER_SIZE];
    
    // Costruisce il percorso completo della directory
    int n = snprintf(full_path, sizeof(full_path), "%s/%s", ft_root_directory, dir_path);

    // Controlla se il percorso è troppo lungo
    if (n >= sizeof(full_path)) {
        char error_msg[] = "ERROR: Percorso troppo lungo";
        write(client_sock, error_msg, sizeof(error_msg));
        return;
    }

    struct stat statbuf;
    
    // Verifica l'esistenza della directory e ottiene le informazioni sullo stato
    if (stat(full_path, &statbuf) != 0 || !S_ISDIR(statbuf.st_mode)) {
        char error_msg[] = "ERROR: La directory non esiste";
        write(client_sock, error_msg, sizeof(error_msg));
        return;
    }

    // Costruisce il comando per elencare i file nella directory
    char command[COMMAND_BUFFER_SIZE];
    int written = snprintf(command, sizeof(command), "ls -la %s", full_path);

    // Controlla se il buffer del comando è sufficientemente grande
    if (written >= sizeof(command)) {
        char error_msg[] = "ERROR: Overflow del buffer del comando";
        write(client_sock, error_msg, sizeof(error_msg));
        return;
    }

    // Apre una pipe per eseguire il comando ls e leggere l'output
    FILE *fp = popen(command, "r");
    if (fp == NULL) {
        char error_msg[] = "ERROR: Errore nell'esecuzione del comando ls";
        write(client_sock, error_msg, sizeof(error_msg));
        return;
    }

    char buffer[BUFFER_SIZE];
    
    // Legge l'output linea per linea e invia al client tramite socket
    while (fgets(buffer, BUFFER_SIZE, fp) != NULL) {
        if (write(client_sock, buffer, strlen(buffer)) < 0) {
            char error_msg[] = "ERROR: Errore nella scrittura sul socket";
            write(client_sock, error_msg, sizeof(error_msg));
            pclose(fp);  // Chiude la pipe prima di uscire
            return;
        }
    }
    
    pclose(fp);  // Chiude la pipe dopo aver letto tutto l'output
}

// Controlla lo spazio di archiviazione disponibile
void check_storage_space(const char *path, size_t file_size) {
    struct statvfs stat;
    if (statvfs(path, &stat) != 0) {
        error("Errore nel ottenere le statistiche del filesystem");
    }
    size_t free_space = stat.f_bsize * stat.f_bavail;
    if (free_space < file_size) {
        fprintf(stderr, "ERROR: Spazio di archiviazione insufficiente\n");
        exit(1);
    }
}

// Funzione eseguita da ogni thread per gestire un client
void *handle_client(void *arg) {
    int client_sock = *((int *)arg);
    free(arg);
    char buffer[BUFFER_SIZE];
    bzero(buffer, BUFFER_SIZE);

    // Riceve il comando dal client
    if (read(client_sock, buffer, BUFFER_SIZE) < 0) {
        error("Errore nella lettura dal socket");
    }

    char command = buffer[0];
    char *file_path = buffer + 1;
    char full_file_path[COMMAND_BUFFER_SIZE];

    // Costruisce il percorso completo del file
    snprintf(full_file_path, sizeof(full_file_path), "%s/%s", ft_root_directory, file_path);
    sanitize_path(full_file_path);

    if (command == 'w') {
        printf("Comando ricevuto: %c\n", command);
        printf("Percorso del file ricevuto: %s\n", full_file_path);

        // Assicura che la directory esista
        char *dir_path = strdup(full_file_path);
        char *last_slash = strrchr(dir_path, '/');
        if (last_slash != NULL) {
            *last_slash = '\0';
            create_directory(dir_path);
        }
        free(dir_path);

        // Verifica se il file esiste già
        if (access(full_file_path, F_OK) != -1) {
            printf("Il file %s esiste già. Comando annullato.\n", full_file_path);
            close(client_sock);
            return NULL;
        }

        // Scrittura di un file sul server
        pthread_mutex_lock(&file_mutex);  // Lock per evitare scritture concorrenti
        int fd = open(full_file_path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd < 0) {
            pthread_mutex_unlock(&file_mutex);
            perror("ERROR opening file");
            close(client_sock);
            return NULL;
        }

        send(client_sock, "OK", strlen("OK"), 0);  // Invia conferma al client

        memset(buffer, 0, strlen(buffer));  // Pulisce il buffer, non necessario perché verrà sovrascritto
        int n, total_bytes_received = 0;    // Variabili per il numero di byte letti e il totale dei byte ricevuti

        // Ciclo per leggere i dati dal socket client e scriverli sul file
        while ((n = read(client_sock, buffer, BUFFER_SIZE)) > 0) {
            // Scrive i dati letti dal socket sul file
            if (write(fd, buffer, n) != n) {
                pthread_mutex_unlock(&file_mutex);  // Sblocca il mutex prima di restituire un errore
                error("ERROR writing to file");     // Errore se non riesce a scrivere tutti i dati sul file
            }
            total_bytes_received += n;  // Aggiorna il totale dei byte ricevuti
        }

        // Gestione degli errori di lettura dal socket
        if (n == -1) {
            pthread_mutex_unlock(&file_mutex);  // Sblocca il mutex prima di restituire un errore
            error("ERROR reading from socket"); // Errore se la lettura dal socket non ha avuto successo
        }

        close(fd);
        pthread_mutex_unlock(&file_mutex);  // Unlock dopo la scrittura
        printf("File %s scritto con successo, Totale byte ricevuti: %d\n", full_file_path, total_bytes_received);

    } else if (command == 'r') {
        printf("Comando ricevuto: %c\n", command);
        printf("Percorso del file ricevuto: %s\n", full_file_path);

        send_file(client_sock, file_path);  // Invia il file al client

    } else if (command == 'l') {
        printf("Comando ricevuto: %c\n", command);
        printf("Percorso del file ricevuto: %s\n", full_file_path);

        list_files(client_sock, file_path);  // Elenca i file nella directory specificata
    }

    close(client_sock);  // Chiude il socket del client
    return NULL;
}

// Funzione principale del server
int main(int argc, char *argv[]) {
    // Verifica degli argomenti della riga di comando
    if (argc < 7) {
        fprintf(stderr, "Utilizzo: %s -a indirizzo_server -p porta_server -d directory_radice\n", argv[0]);
        exit(1);
    }

    char *server_address = NULL;
    int server_port = 0;

    // Parsing degli argomenti della riga di comando
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0) {
            server_address = argv[++i];
        } else if (strcmp(argv[i], "-p") == 0) {
            server_port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-d") == 0) {
            strncpy(ft_root_directory, argv[++i], BUFFER_SIZE - 1);
            ft_root_directory[BUFFER_SIZE - 1] = '\0';  // Assicura che la stringa sia terminata
        }
    }

    // Verifica che tutti i parametri siano stati forniti correttamente
    if (!server_address || !server_port || !ft_root_directory[0]) {
        fprintf(stderr, "Argomenti non validi\n");
        exit(1);
    }

    create_directory(ft_root_directory);  // Crea la directory radice se non esiste

    // Creazione del socket
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        error("Errore nell'apertura del socket");
    }

    // Configurazione dell'indirizzo del server
    struct sockaddr_in serv_addr;
    bzero((char *)&serv_addr, sizeof(serv_addr));  // Pulisce la struttura serv_addr
    serv_addr.sin_family = AF_INET;                // Famiglia di indirizzi: IPv4
    serv_addr.sin_addr.s_addr = inet_addr(server_address);  // Indirizzo IP del server
    serv_addr.sin_port = htons(server_port);       // Porta del server in network byte order

    // Bind del socket all'indirizzo e porta specificati
    if (bind(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        close(sockfd);
        error("Errore nel binding");
    }

    // Inizia ad ascoltare le connessioni in entrata
    listen(sockfd, 5);
    printf("Server in ascolto su %s:%d\n", server_address, server_port);

    // Imposta il gestore per SIGINT (Ctrl+C)
    signal(SIGINT, handle_sigint);

    // Loop principale per gestire le connessioni dei client
    while (!stop) {
        struct sockaddr_in cli_addr;
        socklen_t clilen = sizeof(cli_addr);
        int *newsockfd = malloc(sizeof(int));
        if (!newsockfd) {
            error("Errore nell'allocazione della memoria");
        }

        // Imposta il socket in modalità non bloccante per verificare il flag di stop
        fcntl(sockfd, F_SETFL, O_NONBLOCK);

        *newsockfd = accept(sockfd, (struct sockaddr *)&cli_addr, &clilen);
        if (*newsockfd < 0) {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                // Nessuna connessione in sospeso; dormi per un breve periodo e ricontrolla il flag di stop
                usleep(100000); // Dorme per 100ms
                free(newsockfd);
                continue;
            } else {
                error("Errore su accept");
            }
        }

        // Crea un thread per gestire il client
        pthread_t thread_id;
        pthread_create(&thread_id, NULL, handle_client, (void *)newsockfd);
        pthread_detach(thread_id);  // Detach per consentire la terminazione indipendente del thread
    }

    printf("Spegnimento del server...\n");
    close(sockfd);  // Chiude il socket principale del server
    return 0;
}
