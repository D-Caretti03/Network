#include <asm-generic/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/ip_icmp.h>
#include <netdb.h>
#include <fcntl.h>

#define NET "192.168.1."
#define PORTNO 80
#define PKT_SIZE 64
#define TIMEOUT_MSEC 500
#define TIMEOUT_SEC 0

char *reverseDnsLookUp(char *ip){
  char name[NI_MAXHOST], *ret_name;
  socklen_t len;
  struct sockaddr_in temp;

  temp.sin_family = AF_INET;
  temp.sin_addr.s_addr = inet_addr(ip);
  len = sizeof(temp);

  int ret = getnameinfo((struct sockaddr*)&temp, len, name, sizeof(name), NULL, 0, NI_NAMEREQD);

  if (ret != 0){
    return NULL;
  }

  ret_name = (char*)malloc (strlen(name) + 1);
  strcpy(ret_name, name);
  return ret_name;
}

int tcp_port_open(char *addr, int portno){
  int sockfd = socket(AF_INET, SOCK_STREAM, 0);

  if (sockfd < 0){
    return 0;
  }
  
  struct sockaddr_in target;

  memset(&target, 0, sizeof(target));
  
  target.sin_family = AF_INET;
  target.sin_addr.s_addr = inet_addr(addr);
  target.sin_port = htons(portno);

  fcntl(sockfd, F_SETFL, O_NONBLOCK);
  connect(sockfd, (struct sockaddr*)&target, sizeof(target));

  fd_set fdset;
  FD_ZERO(&fdset);
  FD_SET(sockfd, &fdset);
  struct timeval tv = {TIMEOUT_SEC, TIMEOUT_MSEC * 10};

  if (select(sockfd + 1, NULL, &fdset, NULL, &tv) > 0){
    int so_error;
    socklen_t len = sizeof(so_error);
    getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &so_error, &len);
    if (so_error == 0){
      close (sockfd);
      return 1;
    }
  }

  close(sockfd);
  return 0;
}


int main(int argc, char **argv){
  char addr[16];
  char *name;

  for(int i = 0; i < 255; ++i){
    snprintf(addr, sizeof(addr), "%s%d", NET, i);

    name = reverseDnsLookUp(addr);
    if (name == NULL){
      name = (char *)malloc (strlen(addr) + 1);
      strcpy(name, addr);
    }
    
    printf("%s (%s): ", name, addr);

    if (tcp_port_open(addr, 21) || tcp_port_open(addr, 22) || tcp_port_open(addr, 23) || //FTP, SSH, Telnet 
        tcp_port_open(addr, 25) || tcp_port_open(addr, 53) || tcp_port_open(addr, 80) || tcp_port_open(addr, 443) || //SMTP, DNS, HTTP, HTTPS
        tcp_port_open(addr, 139) || tcp_port_open(addr, 445) || //NetBIOS, SMB
        tcp_port_open(addr, 3389) || //Remote Desktop
        tcp_port_open(addr, 8080) || tcp_port_open(addr, 8443) //Alternative HTTP, HTTPS 
        ){
      printf("\x1b[32mHost is up (TCP port is open)\x1b[39m\n");
    } else{
      printf("\x1b[31mHost is offline\x1b[39m\n");
    }

    if (name) free(name);
  }

  return 0;
}
