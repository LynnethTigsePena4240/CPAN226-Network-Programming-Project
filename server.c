#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 4096

//helper function
const char *get_content_type(const char *filename){
    const char *ext = strrchr(filename, '.');
    if(ext == NULL){
        return "text/plain";
    }

    if (strcmp(ext, ".html") == 0) return "text/html";
    if (strcmp(ext, ".txt") == 0) return "text/plain";
    if (strcmp(ext, ".css") == 0) return "text/css";
    if (strcmp(ext, ".js") == 0) return "application/javascript";
    if (strcmp(ext, ".jpg") == 0) return "image/jpeg";
    if (strcmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcmp(ext, ".png") == 0) return "image/png";
    if (strcmp(ext, ".gif") == 0) return "image/gif";
    if (strcmp(ext, ".pdf") == 0) return "application/pdf";

    return "application/octet-stream";
}

int main(){
    //to store the coket file descriptor
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];
    char method[16];
    char path[256];
    char version[16]; 

    char filename[256];
    char file_buffer[4096];
    char header[256];

    //creates the socket AF_INET = ipv4 sock_stream = tcp
    //0 = default protocol for tcp
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    //error checking if it returns a neg number
    if (server_fd < 0){
        perror("socket");
        exit(EXIT_FAILURE);
    }

    printf("Socket created successfully!\n");

    //port reuse (prevents the "address already in use" error)
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
    perror("setsockopt");
    close(server_fd);
    exit(EXIT_FAILURE);
}

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    //binding to port 8080 so clients know where to connect
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) <0 ){
        perror("bind");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("socket bound to port %d successfully!\n", PORT);

    //listening incoming client connections
    if (listen(server_fd, 5)< 0){
        perror("listen");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    printf("server is now listening on port %d...\n", PORT);

    //server can continuously accept new clients
    while(1){
        printf("waiting for a client to connect..\n");

        //accepting
        //new socket for communication with that client
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0){
            perror("accept");
            continue;
        }
        printf("client connected from %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        //request
        int bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
        if(bytes_received < 0){
            perror("recv");
        }
        else{
            buffer[bytes_received] = '\0';

            //receive the HTTP request sent by the client (browser)
            printf("\n---- HTTP Request ----\n");
            printf("%s\n", buffer);
            printf("-----------------------\n");

            //parsing
            if(sscanf(buffer, "%15s %255s %15s",method,path, version) == 3){
                printf("method: %s\n", method);
                printf("path: %s\n", path);
                printf("version: %s\n", version);

                //only allow GET requests
                if(strcmp(method, "GET") !=0 ){
                    const char *method_not_allowed =
                    "HTTP/1.1 405 Method Not Allowed\r\n"
                    "Content-Type: text/plain\r\n"
                    "Content-Length: 23\r\n"
                    "Connection: close\r\n"
                    "\r\n"
                    "405 Method Not Allowed\n";

                    send(client_fd, method_not_allowed, strlen(method_not_allowed), 0);

                    close(client_fd);
                    continue;
                }

                //if the client requests "/", serve the homepage (index.html)
                if(strcmp(path, "/") == 0 ){
                    strcpy(filename, "index.html");
                }
                // else remove the leading "/" and use the requested filename
                else{
                    strcpy(filename, path + 1);
                }

                //prevents client trying to access file outside of project folder
                if(strstr(filename, "..") != NULL){
                    const char *bad_request_response =
                    "HTTP/1.1 400 Bad Request\r\n"
                    "Content-Type: text/plain\r\n"
                    "Content-Length: 15\r\n"
                    "Connection: close\r\n"
                    "\r\n"
                    "400 Bad Request";

                    send(client_fd, bad_request_response, strlen(bad_request_response), 0);
                    close(client_fd);
                    continue;
                }

                //try to open the requested file
                FILE *file = fopen(filename, "rb");

                //if the file doesnt exsits
                if(file == NULL){
                    const char *not_found_response =
                    "HTTP/1.1 404 Not Found\r\n"
                    "Content-Type: text/plain\r\n"
                    "Content-Length: 13\r\n"
                    "Connection: close\r\n"
                    "\r\n"
                    "404 Not Found";

                    send(client_fd, not_found_response, strlen(not_found_response), 0);
                }
                else{
                    //file exists so send HTTP 200 OK response
                    const char *content_type = get_content_type(filename);
                    sprintf(header,
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Type: %s\r\n"
                    "Connection: close\r\n"
                    "\r\n",
                    content_type);

                    send(client_fd, header, strlen(header), 0);

                    //send file contents
                    size_t bytes_read;
                    while ((bytes_read = fread(file_buffer, 1, sizeof(file_buffer), file)) > 0){
                        send(client_fd, file_buffer, bytes_read, 0);
                    }

                    fclose(file);

                }
            }
            //if the HTTP request cannot be parsed, return 400 Bad Request
            else{
                const char *bad_request_response =
                "HTTP/1.1 400 Bad Request\r\n"
                "Content-Type: text/plain\r\n"
                "Content-Length: 15\r\n"
                "Connection: close\r\n"
                "\r\n"
                "400 Bad Request";
                
                send(client_fd, bad_request_response, strlen(bad_request_response), 0);
            }
        }
        //close the socket cuz everything you open should close
        close(client_fd);
    }
    close(server_fd);
    return 0;
}