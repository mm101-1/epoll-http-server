#include "event_loop.h"

#include <iostream>
#include <string>
#include <sys/epoll.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>

int Eventloop::setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

Eventloop::Eventloop()
    : listen_fd_(-1), epoll_fd_(-1), running_(false)
{
    epoll_fd_ = ::epoll_create1(0);
    if(epoll_fd_ == 0){
        perror("epoll_create1");
    }
}

Eventloop::~Eventloop(){
    if(epoll_fd_ > 0){
        ::close(epoll_fd_);
    }
}
// ==================== 注册 listen_fd ====================
bool Eventloop::addlistenfd(int listen_fd){
    listen_fd_ = listen_fd;
    if(setNonBlocking(listen_fd) < 0){
        perror("listen_fd setNonBlocking");
        return false;
    }
    //注册listen_fd
    epoll_event ev = {};
    ev.events =EPOLLIN;
    ev.data.fd = listen_fd;
    if(::epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, listen_fd, &ev ) < 0){
        perror("epoll_ctl");
        return false;
    }
    return true;
}

// ==================== 注册客户端连接 ====================
bool Eventloop::addConnection(int conn_fd){
    if(setNonBlocking(conn_fd) < 0){
        perror("conn_fd setNonBlocking");
        return false;
    }
    epoll_event ev ={};
    ev.events = EPOLLET | EPOLLIN;
    ev.data.fd = conn_fd;

    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, conn_fd, &ev) < 0) {
        perror("epoll_ctl addConnection");
        return false;
    }
    return true;
}

// ==================== 移除客户端连接 ====================
void Eventloop::removConnection(int conn_fd){
    epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, conn_fd, nullptr);
    close(conn_fd);
}

// ==================== 设置回调 ====================
/*setreadcallback就是个盒子 cb就是函数 
接收了参数不知道咋运行就存到盒子里 然后main里再写cb */
void Eventloop::setReadCallback(ReadCallback cb){
    read_callback = std::move(cb);
}

// ==================== 主循环 ====================
void Eventloop::run(){
    running_ = true;
    struct  epoll_event events[MAX_EVENTS];
    std::cout << "事件循环启动" << std::endl;
    while(running_){
        int n = epoll_wait(epoll_fd_, events, MAX_EVENTS, -1);
        if(n < 0){
            if(errno == EINTR) continue;
            perror("epoll_wait");
            break;
        }

        for(int i =0;i < n;i++){
            int fd =events[i].data.fd;
            uint32_t ev = events[i].events;

            if(fd == listen_fd_){
                handleNewConnection();
            }else{
                if(ev & EPOLLIN) handleClientData(fd); //判断是否可读
                if(ev & EPOLLOUT) handleWritable(fd);  //判断是否可写
            }
        }
    }
}
// ========== handleNewConnection：accept 新连接 ==========
void Eventloop::handleNewConnection(){
    while(true){
        struct  sockaddr_in addr{};
        socklen_t addr_len =sizeof(addr);
        int conn_fd = ::accept(listen_fd_, (sockaddr*)&addr, &addr_len);
        if(conn_fd < 0){
            if(errno == EINTR) continue;

            if(errno == EAGAIN || errno == EWOULDBLOCK)
                break; //没新链接了
            perror("accept");
        }
        setNonBlocking(conn_fd);
        addConnection(conn_fd);

        char ip[INET_ADDRSTRLEN] = {0};
        //需要先把 ip 和 port 提取出来存成变量，再用
        inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
        int port = ntohs(addr.sin_port);
        connections_.emplace(conn_fd, Connection(conn_fd, ip, port));
        std::cout << ip << ":"
                  << ntohs(addr.sin_port) << " fd=" << conn_fd << '\n';
    } 
}

void Eventloop::handleClientData(int fd){
    auto it = connections_.find(fd);
    if(it ==connections_.end()) return;
    HttpRequest req;
    char buf[4096];

    Connection &conn =it->second; // 引用：conn 就是 map 里那个对象本身，不引用就是复制了一个新对象
    while(true){
        ssize_t n = ::recv(fd, buf, sizeof(buf)-1,0);
        if(n > 0){
            conn.read_buffer.append(buf, n);
        }else if(n == 0){
            removConnection(fd);
            connections_.erase(fd);
        }// 客户端关闭连接
        else{
            if(errno == EAGAIN || errno ==EWOULDBLOCK ){
                break;
            } // 读完了，正常
            removConnection(fd);
            connections_.erase(fd);
            return;
            
        }
    }
    // 先让解析器扫描 read_buffer
    if(parser_.parse(req, conn.read_buffer)){
        // 解析完一个完整请求了
        conn.read_buffer.clear();
        parser_.reset();
        read_callback(&conn, &req);

        if(read_callback){
            read_callback(&conn, &req);
        }
    }

}

void Eventloop::handleWritable(int fd){
    auto it = connections_.find(fd);
    if(it == connections_.end()) return;
    Connection &conn =it->second;

    // 发完了，关掉 EPOLLOUT
    if(conn.write_buffer.empty()){
        struct epoll_event ev{};
        ev.events = EPOLLIN | EPOLLET; //关掉"可写"，只留"可读 EPOLLOUT是可写
        ev.data.fd=fd;
        ::epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev);
        return;
    }

    while(true){
        ssize_t n =::send(fd, conn.write_buffer.data(),
                         conn.write_buffer.size(),0);
        if(n > 0){
            conn.write_buffer.erase(0,n); // 删掉已发的
            if(conn.write_buffer.empty()){
                struct epoll_event ev{};
                ev.events =EPOLLET | EPOLLIN;
                ev.data.fd =fd;
                ::epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev);
                return;
            }
        }else if(n ==0){
            removConnection(fd);
            connections_.erase(fd);
            return;
        }else{
            if(errno ==EAGAIN || errno ==EWOULDBLOCK){
                break;
            }
            removConnection(fd);
            connections_.erase(fd);
            return;
        }
    }
}

void Eventloop::sendResponse(int fd){
     auto it = connections_.find(fd);
    if(it == connections_.end()) return;
    Connection &conn =it->second;

    // 发完了，关掉 EPOLLOUT
    if(conn.write_buffer.empty()){
        struct epoll_event ev{};
        ev.events = EPOLLIN | EPOLLET; //关掉"可写"，只留"可读 EPOLLOUT是可写
        ev.data.fd=fd;
        ::epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev);
        return;
    }

    while(true){
        ssize_t n =::send(fd, conn.write_buffer.data(),
                         conn.write_buffer.size(),0);
        if(n > 0){
            conn.write_buffer.erase(0,n); // 删掉已发的
            if(conn.write_buffer.empty()){
                struct epoll_event ev{};
                ev.events =EPOLLET | EPOLLIN;
                ev.data.fd =fd;
                ::epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev);
                return;
            }
        }else if(n ==0){
            removConnection(fd);
            connections_.erase(fd);
            return;
        }
        // 发不完注册EPOLLOUT  handleWritable继续发
        else{
            if(errno ==EAGAIN || errno ==EWOULDBLOCK){
                struct epoll_event ev {};
                ev.events  = EPOLLIN | EPOLLET | EPOLLOUT;   // 注册 EPOLLOUT
                ev.data.fd = fd;
                ::epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev);
                return;
            }
            removConnection(fd);
            connections_.erase(fd);
            return;
        }
    }
}