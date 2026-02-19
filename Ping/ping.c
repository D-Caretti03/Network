#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#define PORTNO 80
#define PKT_SIZE 64
#define TIMEOUT_SEC 5

char *ip_str;
struct sockaddr_in host;
char *name;
int sockfd;
int rx_count = 0;
int tx_count = 0;

void cleanup(int sig) {
  printf("\n--- %s ping statistics ---\n", name);
  float loss = 0.0f;
  if (tx_count > 0) {
    loss = 100.0f * ((float)tx_count - (float)rx_count) / tx_count;
  }
  printf("%d packets transmitted, %d received, %.1f%% packet loss\n", tx_count,
         rx_count, loss);
  if (sockfd >= 0) {
    close(sockfd);
  }
  exit(0);
}

char *dnsLookUp(const char *hostname, struct sockaddr_in *host) {
  char *ip = (char *)malloc(sizeof(char) * NI_MAXHOST);
  struct addrinfo hints, *result, *rp;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  int ret = getaddrinfo(hostname, NULL, &hints, &result);
  if (ret != 0) {
    perror("getaddrinfo");
    free(ip);
    return NULL;
  }
  for (rp = result; rp != NULL; rp = rp->ai_next) {
    if (rp->ai_family == AF_INET) {
      struct sockaddr_in *addr = (struct sockaddr_in *)rp->ai_addr;
      *host = *addr;
      host->sin_port = htons(PORTNO);
      if (inet_ntop(AF_INET, &addr->sin_addr, ip, NI_MAXHOST) == NULL) {
        perror("inet_ntop");
        free(ip);
        freeaddrinfo(result);
        return NULL;
      }
      freeaddrinfo(result);
      return ip;
    }
  }
  freeaddrinfo(result);
  free(ip);
  return NULL;
}

int init_socket() {
  int s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
  if (s < 0) {
    perror("socket");
    return -1;
  }
  struct timeval tv_out;
  tv_out.tv_sec = TIMEOUT_SEC;
  tv_out.tv_usec = 0;
  if (setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv_out, sizeof(tv_out)) < 0) {
    perror("setsockopt SO_RCVTIMEO");
    close(s);
    return -1;
  }
  return s;
}
unsigned short in_checksum(unsigned short *addr, int count) {
  unsigned long sum = 0;
  while (count > 1) {
    sum += *addr++;
    count -= 2;
  }
  if (count > 0) {
    sum += *(unsigned char *)addr;
  }
  sum = (sum >> 16) + (sum & 0xFFFF);
  sum += (sum >> 16);
  return (~sum);
}
void prep_packet(char *sendbuf, int seq) {
  memset(sendbuf, 0, PKT_SIZE);
  struct icmphdr *icmp_pkt = (struct icmphdr *)sendbuf;

  icmp_pkt->type = ICMP_ECHO;
  icmp_pkt->code = 0;
  icmp_pkt->un.echo.id = getpid() & 0xFFFF;
  icmp_pkt->un.echo.sequence = seq;

  memset(sendbuf + sizeof(struct icmphdr), 0x42,
         PKT_SIZE - sizeof(struct icmphdr));

  icmp_pkt->checksum = 0;
  icmp_pkt->checksum = in_checksum((unsigned short *)icmp_pkt, PKT_SIZE);
}
int send_packet(int sockfd, char *sendbuf, struct sockaddr_in *host) {
  int bytes = sendto(sockfd, sendbuf, PKT_SIZE, 0, (struct sockaddr *)host,
                     sizeof(*host));
  if (bytes < 0) {
    perror("sendto");
  }
  return bytes;
}
int receive_packet(int sockfd, char *recvbuf, size_t bufsize,
                   struct sockaddr_in *from) {
  socklen_t fromlen = sizeof(*from);
  int bytes =
      recvfrom(sockfd, recvbuf, bufsize, 0, (struct sockaddr *)from, &fromlen);

  return bytes;
}
void process_reply(char *recvbuf, int bytes, struct timeval *tv_start, struct timeval *tv_end) {
  struct iphdr *ip = (struct iphdr *)recvbuf;
  int iphdrlen = ip->ihl << 2;
  struct icmphdr *icmp = (struct icmphdr *)(recvbuf + iphdrlen);
  char name[NI_MAXHOST];

  if (icmp->type == ICMP_ECHOREPLY && icmp->un.echo.id == (getpid() & 0xFFFF)) {
    rx_count++;
    double rtt = (tv_end->tv_sec - tv_start->tv_sec) * 1000.0 +
                 (tv_end->tv_usec - tv_start->tv_usec) / 1000.0f;

    if (getnameinfo((struct sockaddr *)&host, sizeof(host), name, sizeof(name),
                    NULL, 0, NI_NAMEREQD)) {
      memset(&name, 0, sizeof(name));
    }

    printf("%d bytes from %s (%s): icmp_seq=%d ttl=%d time=%.3f ms\n",
           bytes - iphdrlen, name, ip_str, icmp->un.echo.sequence, ip->ttl,
           rtt);
  }
}
int ping_loop(int sockfd, struct sockaddr_in *host) {
  char sendbuf[PKT_SIZE];
  char recvbuf[PKT_SIZE + sizeof(struct ip)];
  struct sockaddr_in from;
  struct timeval tv_start, tv_end;
  int bytes;
  while (1) {
    prep_packet(sendbuf, tx_count++);
    gettimeofday(&tv_start, NULL);
    bytes = send_packet(sockfd, sendbuf, host);
    if (bytes < 0) {
      continue;
    }
    bytes = receive_packet(sockfd, recvbuf, sizeof(recvbuf), &from);

    gettimeofday(&tv_end, NULL);
    if (bytes < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        printf("Request timeout for icmp_seq=%d\n", tx_count - 1);
      } else {
        perror("recvfrom");
      }
    } else {
      process_reply(recvbuf, bytes, &tv_start, &tv_end);
    }
    sleep(1);
  }
  return 0;
}
int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <hostname>\n", argv[0]);
    exit(1);
  }
  signal(SIGINT, cleanup);
  name = argv[1];
  memset(&host, 0, sizeof(host));
  ip_str = dnsLookUp(name, &host);
  if (!ip_str) {
    fprintf(stderr, "DNS Lookup failed\n");
    exit(1);
  }
  printf("PING %s (%s) %ld bytes of data\n\n", name, ip_str,
         PKT_SIZE - sizeof(struct icmphdr));

  sockfd = init_socket();
  if (sockfd < 0) {
    exit(1);
  }
  return ping_loop(sockfd, &host);

  return 0;
}
