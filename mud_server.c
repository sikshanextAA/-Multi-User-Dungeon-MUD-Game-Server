#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>

#define PORT 4000
#define MAX_CLIENTS 30
#define BUFFER_SIZE 1024

// --- Game World Data ---
typedef struct {
    char name[100];
    char description[512];
    int exits[4]; // N, E, S, W (0 for no exit)
} Room;

Room world[3]; // Room 0 is unused, start at 1

void setup_world() {
    // Room 1: The Town Square
    strcpy(world[1].name, "Town Square");
    strcpy(world[1].description, "You are in the bustling town square. A fountain bubbles in the center.\nPaths lead north and east.");
    world[1].exits[0] = 2; // North to Room 2
    world[1].exits[1] = 0; // No East exit
    world[1].exits[2] = 0; // No South exit
    world[1].exits[3] = 0; // No West exit

    // Room 2: The Northern Gate
    strcpy(world[2].name, "Northern Gate");
    strcpy(world[2].description, "You stand before the imposing northern gate of the town.\nThe town square is to the south.");
    world[2].exits[0] = 0; // No North exit
    world[2].exits[1] = 0; // No East exit
    world[2].exits[2] = 1; // South to Room 1
    world[2].exits[3] = 0; // No West exit
}

// --- Client Data ---
typedef struct {
    int sock_fd;
    char name[50];
    int room_id;
} Client;

Client clients[MAX_CLIENTS];

void send_to_client(int sock_fd, const char *message) {
    send(sock_fd, message, strlen(message), 0);
}

void broadcast(const char *message, int sender_fd) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].sock_fd != 0 && clients[i].sock_fd != sender_fd) {
            send_to_client(clients[i].sock_fd, message);
        }
    }
}

void handle_command(int client_index, char *buffer) {
    char *command = strtok(buffer, " \n\r");
    if (!command) return;

    Client *c = &clients[client_index];

    if (strcmp(command, "look") == 0) {
        send_to_client(c->sock_fd, world[c->room_id].name);
        send_to_client(c->sock_fd, "\n");
        send_to_client(c->sock_fd, world[c->room_id].description);
        send_to_client(c->sock_fd, "\n");
    } else if (strcmp(command, "say") == 0) {
        char *message = strtok(NULL, "\n\r");
        if (message) {
            char broadcast_msg[BUFFER_SIZE];
            sprintf(broadcast_msg, "%s says: %s\n", c->name, message);
            broadcast(broadcast_msg, c->sock_fd);
            send_to_client(c->sock_fd, "You say: ");
            send_to_client(c->sock_fd, message);
            send_to_client(c->sock_fd, "\n");
        }
    } else if (strcmp(command, "go") == 0) {
        char *direction = strtok(NULL, "\n\r");
        int dir_idx = -1;
        if (strcmp(direction, "north") == 0) dir_idx = 0;
        else if (strcmp(direction, "east") == 0) dir_idx = 1;
        else if (strcmp(direction, "south") == 0) dir_idx = 2;
        else if (strcmp(direction, "west") == 0) dir_idx = 3;

        if (dir_idx != -1 && world[c->room_id].exits[dir_idx] != 0) {
            c->room_id = world[c->room_id].exits[dir_idx];
            handle_command(client_index, "look"); // Automatically look after moving
        } else {
            send_to_client(c->sock_fd, "You can't go that way.\n");
        }
    } else {
        send_to_client(c->sock_fd, "Unknown command.\n");
    }
}

int main() {
    int master_socket, new_socket, activity, max_sd;
    struct sockaddr_in address;
    fd_set readfds;

    for (int i = 0; i < MAX_CLIENTS; i++) clients[i].sock_fd = 0;
    setup_world();

    master_socket = socket(AF_INET, SOCK_STREAM, 0);
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    bind(master_socket, (struct sockaddr *)&address, sizeof(address));
    listen(master_socket, 3);
    printf("MUD server listening on port %d\n", PORT);

    while (1) {
        FD_ZERO(&readfds);
        FD_SET(master_socket, &readfds);
        max_sd = master_socket;

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].sock_fd > 0) FD_SET(clients[i].sock_fd, &readfds);
            if (clients[i].sock_fd > max_sd) max_sd = clients[i].sock_fd;
        }

        activity = select(max_sd + 1, &readfds, NULL, NULL, NULL);

        if (FD_ISSET(master_socket, &readfds)) {
            new_socket = accept(master_socket, NULL, NULL);
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].sock_fd == 0) {
                    clients[i].sock_fd = new_socket;
                    sprintf(clients[i].name, "Player%d", i);
                    clients[i].room_id = 1; // Start in Town Square
                    printf("New connection: %s on socket %d\n", clients[i].name, new_socket);
                    send_to_client(new_socket, "Welcome to the C MUD!\n");
                    handle_command(i, "look");
                    break;
                }
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (FD_ISSET(clients[i].sock_fd, &readfds)) {
                char buffer[BUFFER_SIZE] = {0};
                int valread = read(clients[i].sock_fd, buffer, BUFFER_SIZE);
                if (valread == 0) {
                    printf("%s disconnected.\n", clients[i].name);
                    close(clients[i].sock_fd);
                    clients[i].sock_fd = 0;
                } else {
                    handle_command(i, buffer);
                }
            }
        }
    }
    return 0;
}