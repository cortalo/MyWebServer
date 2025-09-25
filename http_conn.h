#ifndef HTTPCONNECTION_H
#define HTTPCONNECTION_H

#include <sys/epoll.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <stdarg.h>
#include <errno.h>
#include "locker.h"
#include <sys/uio.h>

class http_conn
{
private:
    /* data */
    int m_sockfd; // this HTTP connected socket
    sockaddr_in m_address; // socket address
public:

    static int m_epollfd; // all soockets are registered to the same epoll
    static int m_user_count; // statistic user count

    http_conn() {}
    ~http_conn() {}
    void process(); // handle client request
    void init(int sockfd, const sockaddr_in & addr); // init new accepted connection
    void close_conn();
    bool read(); // nonblocking read
    bool write(); // nonblocking write
};



#endif