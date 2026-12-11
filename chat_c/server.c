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
#define MAX_CLIENTS 64
#define BUF_SIZE 64

int main(void) {
	int listener = socket(AF_INET, SOCK_STREAM, 0);
	if (listener < 0) {
		perror("socket");
		return 1;
	}

	int opt = 1;
	setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	struct sockaddr_in addr = {0};
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(PORT);

	if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		perror("bind");
		close(listener);
		return 1;
	}

	if (listen(listener, 16) < 0) {
		perror("listen");
		close(listener);
		return 1;
	}

	struct pollfd fds[MAX_CLIENTS + 1];
	for (int i = 0; i < MAX_CLIENTS + 1; i++) {
		fds[i].fd = -1;
		fds[i].events = 0;
	}

	fds[0].fd = listener;
	fds[0].events = POLLIN;

	printf("Server in ascolto sulla porta %d...\n", PORT);

	while(1) {
		int ready = poll(fds, MAX_CLIENTS + 1, -1);
		if (ready < 0) {
			perror("poll");
			break;
		}

		if (fds[0].revents & POLLIN) {
			int client_fd = accept(listener, NULL, NULL);
			if (client_fd >= 0) {
				int added = 0;
				for (int i = 1; i < MAX_CLIENTS + 1; i++) {
					if (fds[i].fd == -1) {
						fds[i].fd = client_fd;
						fds[i].events = POLLIN;
						added = 1;
						printf("Nuovo client connesso (fd %d)\n", client_fd);
						break;
					}
				}
				if(!added) {
					close(client_fd);
				}
			}
		}
		for (int i = 1; i < MAX_CLIENTS + 1; i++) {
			int fd = fds[i].fd;
			if (fd == -1) continue;
			
			if (fds[i].revents & (POLLIN | POLLHUP | POLLERR)) {
				char buf[BUF_SIZE];
				ssize_t n = recv(fd, buf, sizeof(buf) - 1, 0);
				if (n <= 0) {
					close(fd);
					fds[i].fd = -1;
					fds[i].events = 0;
					printf("Client disconesso (fd %d)\n", fd);
				} else {
					buf[n] = '\0';
					for (int j = 1; j < MAX_CLIENTS + 1; j++) {
						int peer = fds[j].fd;
						if (peer != -1 && peer != fd) {
							send(peer, buf, (size_t)n, 0);
						}
					}
				}
			}
		}
	}

	for (int i = 0; i < MAX_CLIENTS + 1; i++) {
		if (fds[i].fd != -1) close (fds[i].fd);
	}
	return 0;
}
