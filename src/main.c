#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <sys/epoll.h>
#include <errno.h>

#define MAX_EVENTS 64

void set_nonblocking(int fd){
	int flags=fcntl(fd,F_GETFL,0);
	fcntl(fd,F_SETFL,flags | O_NONBLOCK);
}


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

	set_nonblocking(server_fd);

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

void send_error(int client_fd,int code,const char *status_text){
	char response[256];
	int body_len=snprintf(NULL,0,"%d %s",code,status_text);
	int len=snprintf(response,sizeof(response),
		"HTTP/1.1 %d %s\r\n"
		"Content-Type: text/plain\r\n"
		"Content-Length: %d\r\n"
		"Connection: close\r\n"
        	"\r\n"
		"%d %s\n",
		code,status_text,body_len,code,status_text);
	write(client_fd,response,len);
}

void send_file(int client_fd,const char *filepath,off_t file_size,int is_head){
	char header[512];
	int header_len=snprintf(header,sizeof(header),
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: %s\r\n"
			"Content-Length: %ld\r\n"
			"Connection: close\r\n"
			"\r\n",
			get_mime_type(filepath),file_size);
	write(client_fd,header,header_len);

	if(is_head) return;

	int file_fd=open(filepath,O_RDONLY);
	if(file_fd>=0){
		off_t offset=0;
		while(offset<file_size){
			ssize_t sent =sendfile(client_fd,file_fd,&offset,file_size-offset);
			if(sent<0){
				if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
				break;
			}
			if(sent==0) break;
		}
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
	if(strcmp(method,"GET")!=0&&strcmp(method,"HEAD")!=0){
		send_error(client_fd,405,"METHOD NOT ALLOWED");
		return;
	}
	if(strstr(path,"..")!=NULL){
		send_error(client_fd,403,"FORBIDDEN");
		return;
	}
	if(strcmp(path,"/")==0){
		strcpy(path,"/index.html");
	}
	char filepath[512];
	snprintf(filepath,sizeof(filepath),"./public%s",path);
	struct stat st;
	if(stat(filepath,&st)<0||!S_ISREG(st.st_mode)){
		send_error(client_fd,404,"NOT FOUND");
		return;
	}
	int is_head = (strcmp(method, "HEAD") == 0);
	send_file(client_fd,filepath,st.st_size,is_head);
}

int main(void) {
	int server_fd = create_server_socket(8080);
	if (server_fd < 0) { return 1;}
	printf("Listening on http://localhost:8080\n");

	int epfd=epoll_create1(0);
	if(epfd<0){perror("epoll_create1");return 1;}
	struct epoll_event ev={.events=EPOLLIN,.data.fd=server_fd};
	epoll_ctl(epfd,EPOLL_CTL_ADD,server_fd,&ev);
	struct epoll_event events[MAX_EVENTS];
	while (1) {
		int n=epoll_wait(epfd,events,MAX_EVENTS,-1);
		for(int i=0;i<n;i++){
			if(events[i].data.fd==server_fd){
				while(1){
					int client_fd = accept(server_fd, NULL, NULL);
                			if (client_fd < 0) {
						if(errno==EAGAIN||errno==EWOULDBLOCK) break;
					 	else {perror("accept");break;}	
					}
					set_nonblocking(client_fd);
					struct epoll_event client_ev={.events=EPOLLIN,.data.fd=client_fd};
					epoll_ctl(epfd,EPOLL_CTL_ADD,client_fd,&client_ev); 	
				}
			}
			else{
				int fd=events[i].data.fd;
				handle_client(fd);
				epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL);
				close(fd);
			}
		}
	}
	close(server_fd);
	close(epfd);
	return 0;
}

