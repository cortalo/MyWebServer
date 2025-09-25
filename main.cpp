#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include "locker.h"
#include "threadpool.h"
#include <signal.h>
#include "http_conn.h"

#define MAX_FD 65535 // max file descriptor numeber
#define MAX_EVENT_NUMBER 10000 // max listen event number

// add signal capture
void addsig(int sig, void(handler)(int)) {
    struct sigaction sa;
    memset(&sa, '\0', sizeof(sa));
    sa.sa_handler = handler;
    sigfillset(&sa.sa_mask);
    sigaction(sig, &sa, NULL);
}

// add file descriptor into epoll
extern void addfd(int epollfd, int fd, bool one_shot);
// delete file descriptor from epoll
extern void removefd(int epollfd, int fd);
// modify fd
extern void modfd(int epollfd, int fd, int ev);

int main(int argc, char* argv[]) {

    if(argc <= 1) {
        printf("%s port_number\n", basename(argv[0]));
        exit(-1);
    }

    // get port number
    int port = atoi(argv[1]);

    // handle SIGPIPE
    addsig(SIGPIPE, SIG_IGN);

    // init thread pool
    threadpool<http_conn> * pool = NULL;
    try{
        pool = new threadpool<http_conn>;
    } catch(...) {
        exit(-1);
    }

    // create an array storing all clients
    http_conn * users = new http_conn[ MAX_FD ];

    int listenfd = socket(PF_INET, SOCK_STREAM, 0);

    // set port reuse
    int reuse = 1;
    setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    // bind
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);
    bind(listenfd, (struct sockaddr*)&address, sizeof(address));

    // listen
    listen(listenfd, 5);

    // init epoll, event array
    epoll_event events[MAX_EVENT_NUMBER];
    int epollfd = epoll_create(5);

    // add listenfd into epollfd
    addfd(epollfd, listenfd, false);
    http_conn::m_epollfd = epollfd;

    while(true) {
        int num = epoll_wait(epollfd, events, MAX_EVENT_NUMBER, -1);
        if( (num < 0) && (errno != EINTR)) {
            printf("epoll failure\n");
            break;
        }

        // iter over epoll results
        for(int i = 0; i < num; i++) {
            int sockfd = events[i].data.fd;
            if(sockfd == listenfd) {
                // client connection
                struct sockaddr_in client_address;
                socklen_t client_addrlen = sizeof(client_address);

                int connfd = accept(listenfd, (struct sockaddr*)&client_address, &client_addrlen);

                if(http_conn::m_user_count >= MAX_FD) {
                    // reach max connection number
                    // TODO: write message to client, e.g., server is busy
                    close(connfd);
                    continue;
                }
                // init new client infomation and store in array
                users[connfd].init(connfd, client_address);
            } else if(events[i].events & (EPOLLRDHUP | EPOLLHUP | EPOLLERR)) {
                // client stops or error
                users[sockfd].close_conn();
            } else if(events[i].events & EPOLLIN) {
                if(users[sockfd].read()) {
                    // real all data once
                    pool->append(users + sockfd);
                } else {
                    users[sockfd].close_conn();
                }
            } else if(events[i].events & EPOLLOUT) {
                if( !users[sockfd].write() ) // write all data once
                {
                    users[sockfd].close_conn();
                }
            }
        }
    }

    close(epollfd);
    close(listenfd);
    delete [] users;
    delete pool;

    return 0;
}