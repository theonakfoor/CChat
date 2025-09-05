#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>

#define CLIENT_LIMIT 10
#define BUFFER_LENGTH 2048
#define PORT 7684

static int connections = 0;
static int pid = 0;

static volatile int continueRunning = 1;

typedef struct {
	struct sockaddr_in addr;
	int fd;
	int pid;
	char username[128];
} clientc;

clientc *clients[CLIENT_LIMIT];

pthread_mutex_t client_mutex = PTHREAD_MUTEX_INITIALIZER;

FILE *fp;

void trim_lf(char* arr, int len) {
	for (int i=0; i<len; i++) {
		if(arr[i] == '\n') {
			arr[i] = '\0';
			break;
		}
	}
}

void handle_esc(int x) {
	fclose(fp);
	continueRunning = 0;
	exit(0);
}

void handle_connection(clientc *client) {
	pthread_mutex_lock(&client_mutex);
	for(int i=0; i<CLIENT_LIMIT; i++) {
		if(!clients[i]) {
			clients[i] = client;
			break;
		}
	}
	pthread_mutex_unlock(&client_mutex);
}

void handle_disconnection(int pid) {
	pthread_mutex_lock(&client_mutex);
	for(int i=0; i<CLIENT_LIMIT; i++) {
		if(clients[i] && clients[i]->pid == pid) {
			clients[i] = NULL;
			break;
		}
	}
	pthread_mutex_unlock(&client_mutex);
}	

void send_message(char *msg, int pid) {
	pthread_mutex_lock(&client_mutex);
	for(int i=0; i<CLIENT_LIMIT; i++) {
		if(clients[i] && clients[i]->pid != pid) {
			if(send(clients[i]->fd, msg, strlen(msg), 0) < 0) {
				printf("Error: Could not distribute message to connected clients...\n");
				break;
			}
		}
	}
	pthread_mutex_unlock(&client_mutex);
}

void *handle_client(void *client) {

	char buffer[BUFFER_LENGTH];
	char username[128];

	connections++;
	clientc *cli = (clientc*) client;

	if(recv(cli->fd, username, sizeof(username), 0) < 1 || strlen(username) < 2 || strlen(username) > 128) {
		printf("Error: Non-existant/invalid username received.");
		return NULL;
	} else {
		strcpy(cli->username, username);
		sprintf(buffer, "%s joined the conversation.\n", cli->username);
		printf("%s", buffer);
		fprintf(fp, buffer);
		send_message(buffer, cli->pid);
	}

	memset(buffer, 0, BUFFER_LENGTH);
	
	while(1) {
		int received = recv(cli->fd, buffer, BUFFER_LENGTH, 0);

		if(received > 0 && strlen(buffer) > 0) {
			send_message(buffer, cli->pid);
			trim_lf(buffer, strlen(buffer));
			
			printf("%s\n", buffer);
			fprintf(fp, "%s\n", buffer);

			memset(buffer, 0, BUFFER_LENGTH);
		} else if(received == 0 || strcmp(buffer, "exit") == 0) {
			sprintf(buffer, "%s has left the conversation.\n", cli->username);
			printf("%s", buffer);
			fprintf(fp, buffer);
			send_message(buffer, cli->pid);
			memset(buffer, 0, BUFFER_LENGTH);
			break;
		} else {
			printf("Error: Received -1 status code.\n");
			memset(buffer, 0, BUFFER_LENGTH);
			break;
		}
	}
	
	close(cli->fd);
	handle_disconnection(cli->pid);
	free(cli);
	connections--;

	pthread_detach(pthread_self());
}

int main() {

	printf("Starting server...\n");

	struct sockaddr_in server_addr;
	struct sockaddr_in client_addr;

	pthread_t tid;

	int fd = socket(AF_INET, SOCK_STREAM, 0);
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(PORT);
	server_addr.sin_addr.s_addr = INADDR_ANY;

	bind(fd, (struct sockaddr*)&server_addr, sizeof(server_addr));
	listen(fd, CLIENT_LIMIT);

	fp = fopen("chat_history", "w");

	printf("Server started.\n\n");

	signal(SIGINT, handle_esc);

	while(continueRunning) {
		socklen_t clilen = sizeof(client_addr);
		int clifd = accept(fd, (struct sockaddr*)&client_addr, &clilen);

		clientc *cli = (clientc*)malloc(sizeof(clientc));
		cli->addr = client_addr;
		cli->fd = clifd;
		cli->pid = pid++;

		handle_connection(cli);
		pthread_create(&tid, NULL, &handle_client, (void*)cli);

		sleep(1);
	}

	fclose(fp);

	return 0;
}
