#ifndef NSP_SOCKET_H
#define NSP_SOCKET_H
/* No network under ndless; only what headers mention. */
typedef unsigned int socklen_t;
struct sockaddr { unsigned short sa_family; char sa_data[14]; };
struct in_addr { unsigned int s_addr; };
struct sockaddr_in { unsigned short sin_family, sin_port; struct in_addr sin_addr; };
struct sockaddr_un { unsigned short sun_family; char sun_path[4]; };
struct addrinfo;
#endif
