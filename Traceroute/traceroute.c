#include <netinet/in.h>
#include <netinet/ip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/ip_icmp.h>
#include <errno.h>
#include <sys/time.h>

#define PKT_SIZE 60
#define PORTNO 80

int sockfd = -1;
char *ip_str, *name;
struct sockaddr_in host;
int max_hops = 30;
int timeout_sec = 2;
int timeout_usec = 0;

unsigned short in_checksum(unsigned short *addr, int count){
  unsigned long sum = 0;

  while(count > 1){
    sum += *addr++;
    count -= 2;
  }

  if (count > 0){
    sum += *(unsigned char *)addr;
  }

  sum = (sum >> 16) + (sum & 0xFFFF);
  sum += (sum >> 16);

  return (~sum);
}

char *dnsLookUp(char *hostname){
  char *ip = (char *)malloc(NI_MAXHOST);
  struct addrinfo hints, *result, *rp;
  memset(&hints, 0, sizeof(hints));

  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_RAW;

  int ret = getaddrinfo(hostname, NULL, &hints, &result);
  if (ret){
    perror("getaddrinfo");
    free(ip);
    return NULL;
  }

  for (rp = result; rp != NULL; rp = rp->ai_next){
    if (rp->ai_family == AF_INET){
      struct sockaddr_in *addr = (struct sockaddr_in *)rp->ai_addr;      

      host = *addr;
      host.sin_port = htons(PORTNO);

      if (inet_ntop(AF_INET, &addr->sin_addr, ip, NI_MAXHOST) == NULL){
        perror("inet_ntop");
        free(ip);
        freeaddrinfo(result);
        return NULL;
      }

      freeaddrinfo(result);
      return ip;
    }
  }

  free(ip);
  freeaddrinfo(result);
  return NULL;
}

int init_socket(){
  int s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);

  if (s < 0){
    perror("socket");
    return -1;
  }

  struct timeval timeout;
  timeout.tv_sec = timeout_sec;
  timeout.tv_usec = timeout_usec;

  if (setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0){
    perror("setsockopt SO_RCVTIMEO");
    close (s);
    return -1;
  }

  return s;
}


void prep_packet(char *sendbuf, int ttl){
  memset(sendbuf, 0, PKT_SIZE);
  struct icmphdr *icmp = (struct icmphdr*)sendbuf;

  icmp->type = ICMP_ECHO;
  icmp->code = 0;
  icmp->un.echo.id = getpid() & 0xFFFF;
  icmp->un.echo.sequence = ttl;

  memset(sendbuf + sizeof(struct icmphdr), 0x42, PKT_SIZE - sizeof(struct icmphdr));

  icmp->checksum = 0;
  icmp->checksum = in_checksum((unsigned short*)icmp, PKT_SIZE);
}

int receive_packet(char *buf, int bufsize){
  int bytes = recv(sockfd, buf, bufsize, 0);

  if (bytes < 0){
    if (errno == EAGAIN || errno == EWOULDBLOCK){
      return -1;
    } else {
      perror("recv");
      return -1;
    }
  }

  return bytes;
}

int process_reply(char *buf, int ttl, double *rtt, const int *bytes){
  struct iphdr *ip = (struct iphdr *) buf;
  int iphdrlen = ip->ihl << 2;
  struct icmphdr *icmp = (struct icmphdr *) (buf + iphdrlen);

  if (icmp->type == ICMP_TIME_EXCEEDED || icmp->type == ICMP_ECHOREPLY){
    char src[16];

    struct in_addr router_addr;
    router_addr.s_addr = ip->saddr;
    
    inet_ntop(AF_INET, &router_addr.s_addr, src, sizeof(src));

    char name_src[NI_MAXHOST];

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr = router_addr;

    int ret = getnameinfo((struct sockaddr *)&sa, sizeof(sa), name_src, sizeof(name_src), NULL, 0, NI_NAMEREQD);

    if (ret == 0 && strlen(name_src) > 0){
      printf("%s (%s) ", name_src, src);
      for (int i = 0; i < 3; ++i){
        if (bytes[i] < 0){
          printf(" * ");
        } else if (bytes[i] > 0){
          printf(" %.3f ms ", rtt[i]);
        }
        fflush(stdout);
      }
    } else {
      printf("%s (%s) ", src, src);
      for (int i = 0; i < 3; ++i){
        if (bytes[i] < 0){
          printf(" * ");
        } else if (bytes[i] > 0){
          printf(" %.3f ms ", rtt[i]);
        }
        fflush(stdout);
      }
    }

    puts("");

    if (icmp->type == ICMP_ECHOREPLY) return 1;
  }

  return 0;
}

int send_and_receive(struct timeval *start, struct timeval *end, char *sendbuf, int sendbuflen, char *recvbuf, int recvbuflen){
  gettimeofday(start, NULL);

  sendto(sockfd, sendbuf, sendbuflen, 0, (struct sockaddr *)&host, sizeof(host));

  int bytes = receive_packet(recvbuf, recvbuflen);

  gettimeofday(end, NULL);

  return bytes;
}

double calc_rtt(struct timeval start, struct timeval end){
  double rtt = (end.tv_sec - start.tv_sec) * 1000.0f + (end.tv_usec - start.tv_usec) / 1000.0f;

  return rtt;
}

void traceroute(void) {
  char sendbuf[PKT_SIZE];
  char recvbuf[PKT_SIZE + sizeof(struct iphdr)];

  struct timeval tv_start, tv_end;
  int ttl;

  int bytes[3];
  double rtt[3];
  int reply;

  for (ttl = 1; ttl < max_hops; ++ttl) {
    reply = 0;
    printf("%2d  ", ttl);
    fflush(stdout);

    setsockopt(sockfd, IPPROTO_IP, IP_TTL, &ttl, sizeof(ttl));
    prep_packet(sendbuf, ttl);

    for (int i = 0; i < 3; ++i) {
      bytes[i] = send_and_receive(&tv_start, &tv_end, sendbuf, sizeof(sendbuf),
                                  recvbuf, sizeof(recvbuf));
      rtt[i] = calc_rtt(tv_start, tv_end);

      reply |= (bytes[i] > 0);
    }

    if (!reply) {
      puts(" *  *  *");
    } else {
      if (process_reply(recvbuf, ttl, rtt, bytes) == 1) {
        return;
      }
    }
    fflush(stdout);
  }
}

int main(int argc, char **argv){
  if (argc < 2){
    fprintf(stderr, "Usage: %s <host> [timeout s] [timeout ms]\n", argv[0]);
    exit(1);
  }

  if (argc == 3){
    timeout_sec = atoi(argv[2]);
  } else if (argc == 4) {
    timeout_sec = atoi(argv[2]);
    timeout_usec = atoi(argv[3]) * 1000.0f;
  } else if (argc > 4){
    fprintf(stderr, "Usage: %s <host> [timeout s] [timeout ms]\n", argv[0]);
    exit (1);
  }

  name = argv[1];
  memset(&host, 0, sizeof(host));

  ip_str = dnsLookUp(name);
  if (!ip_str){
    fprintf(stderr, "DNS Lookup failed\n");
    exit (1);
  }

  printf("traceroute to %s (%s), %d hops max, %d bytes packets\n", name, ip_str, max_hops, PKT_SIZE);

  sockfd = init_socket();
  if (sockfd < 0){
    exit(1);
  }

  traceroute();
  
  return 0;
}
