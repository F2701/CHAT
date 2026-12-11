#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 5555
#define MAX_NOME 16
#define MAX_RIGA 512
#define BUF_SIZE 1024

static void rimuovi_acapo(char *s) {
	size_t len = strlen(s);
	while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
		s[len - 1] = '\0';
		len--;
	}
}

static void svuota_stdin(void) {
	int c;
	while ((c = getchar()) != '\n' && c != EOF) {
	}
}

static void ridisegna_riga(const char *nome, const char *parziale) {
	printf("\r\033[2K[%s] > %s", nome, parziale);
}

int main(int argc, char *argv[]) {
	if(argc != 2) {
		fprintf(stderr, "Uso: %s <ip_server>\n", argv[0]);
		return 1;
	}

	const char *server_ip = argv[1];

	int sock = socket(AF_INET, SOCK_STREAM, 0);
	if (sock < 0) {
		perror("socket");
		return 1;
	}

	struct sockaddr_in srv_addr = {0};
	srv_addr.sin_family = AF_INET;
	srv_addr.sin_port = htons(PORT);

	if (inet_pton(AF_INET, server_ip, &srv_addr.sin_addr) <= 0) {
		fprintf(stderr, "Indirizzo IP non valido: %s\n", server_ip);
		close(sock);
		return 1;
	}

	if (connect(sock, (struct sockaddr *)&srv_addr, sizeof(srv_addr)) < 0) {
		perror("connect");
		close(sock);
		return 1;
	}

	char nome[MAX_NOME + 1] = {0};
	while(1) {
		printf("Inserisci il tuo nickname qua (massimo %d caratteri): ", MAX_NOME);
		fflush(stdout);

		if (fgets(nome, sizeof(nome), stdin) == NULL) {
			close(sock);
			return 0;
		}

		if(strchr(nome, '\n') == NULL) {
			svuota_stdin();
		}

		rimuovi_acapo(nome);
		if (strlen(nome) > 0) {
			break;
		}
		printf("Non rompere, metti un nome che non sia vuoto!\n");
	}

	printf("Connesso a %s:%d, con username: %s Scrivi un messaggio e premi Invio.\n", server_ip, PORT, nome);
	char riga_corrente[MAX_RIGA] = {0};
	size_t len_corrente = 0;
	ridisegna_riga(nome, riga_corrente);

	struct pollfd fds[2];
	fds[0].fd = STDIN_FILENO;
	fds[0].events = POLLIN;

	fds[1].fd = sock;
	fds[1].events = POLLIN;

	char buf[BUF_SIZE];

	while (1) {
		int ready = poll(fds, 2, -1);
		if (ready < 0) {
			perror("poll");
			break;
		}

		if (fds[1].revents & (POLLIN | POLLHUP | POLLERR)) {
			ssize_t n = recv(sock, buf, sizeof(buf) - 1, 0);
			if (n <= 0) {
				printf("\r\033[2K");
				if (n == 0) {
					printf("\nServer disconesso.\n");
				} else {
					perror("recv");
				}
				break;
			}
			buf[n] = '\0';

			printf("\r\033[2K%s", buf);
            		if (buf[n - 1] != '\n') {
                		printf("\n");
           	        }
		}
		ridisegna_riga(nome, riga_corrente);

		if (fds[0].revents & POLLIN) {
			char ch;
			ssize_t r = read(STDIN_FILENO, &ch, 1);
			if (r <= 0) {
				printf("\r\033[2K");
               			break;
			}

			if (ch == '\n') {
				riga_corrente[len_corrente] = '\0';
				if (len_corrente > 0) {
					char pacchetto[MAX_NOME + MAX_RIGA + 8];
					int scritto = snprintf(pacchetto, sizeof(pacchetto), "[%s] \"%s\"\n", nome, riga_corrente);
					if (scritto > 0) {
						if (send(sock, pacchetto, (size_t)scritto, 0) < 0) {
							perror("error");
							break;
					}
				}
			}
			len_corrente = 0;
			riga_corrente[0] = '\0';
			ridisegna_riga(nome, riga_corrente);
		} else if (ch == 127 || ch == '\b') {
			if (len_corrente > 0) {
				len_corrente--;
				riga_corrente[len_corrente] = '\0';
				ridisegna_riga(nome, riga_corrente);
			}
		} else if ((unsigned char)ch >= 32 && len_corrente < MAX_RIGA - 1) {
			riga_corrente[len_corrente++] = ch;
			riga_corrente[len_corrente] = '\0';
			ridisegna_riga(nome, riga_corrente);
			}
		}
	}

	close(sock);
	return 0;
}
