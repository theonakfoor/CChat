#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>

#define BUFFER_LENGTH 2048
#define PORT 7684

char username[128];
int fd = 0;
int flag = 0;

void clear_stdout() {
	printf("%s", "> ");
	fflush(stdout);
}

void trim_lf(char* arr, int len) {
	for(int i=0; i < len; i++) {
		if(arr[i] == '\n') {
			arr[i] = '\0';
			break;
		}
	}
}

void send_handler() {
	char msg[BUFFER_LENGTH] = {};
	char buffer[BUFFER_LENGTH + 128] = {};

	while(1) {
		clear_stdout();
		fgets(msg, BUFFER_LENGTH, stdin);
		trim_lf(msg, BUFFER_LENGTH);

		if(strcmp(msg, "exit") == 0) {
			flag = 1;
			break;
		} else {
			sprintf(buffer, "%s: %s\n", username, msg);
			send(fd, buffer, strlen(buffer), 0);
		}

		memset(buffer, 0, BUFFER_LENGTH + 128);
		memset(msg, 0, BUFFER_LENGTH);
	}	
}

void receive_handler() {
	char msg[BUFFER_LENGTH] = {};

	while(1) {
		int received = recv(fd, msg, BUFFER_LENGTH, 0);
		if(received > 0) {
			printf("%s", msg);
			clear_stdout();
		} else {
			break;
		}
		memset(msg, 0, sizeof(msg));
	}
}

int main() {
	
	printf("Please enter a username: ");
	fgets(username, 128, stdin);
	trim_lf(username, strlen(username));

	struct sockaddr_in server_addr;
	fd = socket(AF_INET, SOCK_STREAM, 0);
	server_addr.sin_family = AF_INET;
	server_addr.sin_addr.s_addr = INADDR_ANY;
	server_addr.sin_port = htons(PORT);

	int status = connect(fd, (struct sockaddr*) &server_addr, sizeof(server_addr));
	if(status > -1) {
		send(fd, username, sizeof(username), 0);

		pthread_t send_thread;
		pthread_create(&send_thread, NULL, (void*) send_handler, NULL);

		pthread_t recv_thread;
		pthread_create(&recv_thread, NULL, (void*) receive_handler, NULL);
	
		while(1) {
			if(flag) {
				printf("\bGoodbye.\n");
				break;
			}
		}	

		close(fd);

	} else {
		printf("Error: Could not connect to chat server. Please try again.\n");
	}

	return 0;
}	
