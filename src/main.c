#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/sendfile.h>
#include <sys/stat.h>

int create_server_socket(int port){
	int server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0) { perror("socket"); return -1; }

	int opt = 1;
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	struct sockaddr_in addr = {
		.sin_family = AF_INET,
        	.sin_addr.s_addr = INADDR_ANY,
        	.sin_port = htons(port)
	};
	if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        	perror("bind");
		close(server_fd);
        	return -1;
	}
	if (listen(server_fd, SOMAXCONN) < 0) {
        	perror("listen");
		close(server_fd);
        	return -1;
	}
	return server_fd;
	
}

const char *get_mime_type(const char *filepath){
	const char *ext=strrchr(filepath,'.');
	if(!ext){
		return "application/octet-stream";
	}
	else if(strcmp(ext,".html")==0){
		return "text/html";
	}
	else if(strcmp(ext,".css")==0){
		return "text/css";
	}
	else if(strcmp(ext,".js")==0){
		return "application/javascript";
	}
	else{
		return "application/octet-stream";
	}
}

void send_404(int client_fd){
	const char *response =
		"HTTP/1.1 404 Not Found\r\n"
		"Content-Type: text/plain\r\n"
		"Content-Length: 13\r\n"
		"Connection: close\r\n"
        	"\r\n"
		"404 Not Found";
	write(client_fd,response,strlen(response));
}

void send_file(int client_fd,const char *filepath,off_t file_size){
	char header[512];
	int header_len=snprintf(header,sizeof(header),
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: %s\r\n"
			"Content-Length: %ld\r\n"
			"Connection: close\r\n"
			"\r\n",
			get_mime_type(filepath),file_size);
	write(client_fd,header,header_len);

	int file_fd=open(filepath,O_RDONLY);
	if(file_fd>=0){
		sendfile(client_fd,file_fd,NULL,file_size);
		close(file_fd);
	}

}

void handle_client(int client_fd){
	char buf[4096]={0};
	char method[20];
	char path[256];
	char protocol[20];
	ssize_t n=read(client_fd,buf,sizeof(buf)-1);
	if(n<=0) return;
	if(sscanf(buf,"%19s %255s %19s",method,path,protocol)!=3) return;
	printf("%s %s %s\n", method, path, protocol);
	if(strstr(path,"..")!=NULL) return;
	if(strcmp(path,"/")==0){
		strcpy(path,"/index.html");
	}
	char filepath[512];
	snprintf(filepath,sizeof(filepath),"./public%s",path);
	struct stat st;
	if(stat(filepath,&st)<0||!S_ISREG(st.st_mode)){
		send_404(client_fd);
		return;
	}
	send_file(client_fd,filepath,st.st_size);
}

int main(void) {
    int server_fd = create_server_socket(8080);

    if (server_fd < 0) { return 1;}
    printf("Listening on http://localhost:8080\n");

//    const char *response =
//        "HTTP/1.1 200 OK\r\n"
//        "Content-Type: text/plain\r\n"
//        "Content-Length: 13\r\n"
//        "Connection: close\r\n"
//        "\r\n"
//        "Hello, World!";

    while (1) {
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd < 0) { continue; }
	handle_client(client_fd);

	
        close(client_fd);
    }

    close(server_fd);
    return 0;
}
