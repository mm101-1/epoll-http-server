#ifndef EVENT_LOOP_H
#define EVENT_LOOP_H

#include "../connection/connection.h"
#include "../http_parser.h"
#include <functional>
#include <memory>
#include <fcntl.h>
#include <unordered_map>

class Eventloop{

public:

    //using ConnectionPtr = std::shared_ptr<Concention>;
    using ReadCallback = std::function<void(Connection*, HttpRequest*)>;

    Eventloop();

    ~Eventloop();

    //禁止拷贝构造拷贝赋
    Eventloop (const Eventloop&) = delete;
    Eventloop& operator = (const Eventloop&) =delete;

    static int setNonBlocking(int fd);

    bool addlistenfd(int listen_fd);

    bool addConnection(int conn_fd);

    void removConnection(int conn_fd);

    void setReadCallback(ReadCallback cb);//read_callback就是盒子里装的函数

    void run();

    void sendResponse(int fd);

private:
    int listen_fd_;
    int epoll_fd_;
    bool running_;

    HttpParser parser_;

    ReadCallback read_callback;

    std::unordered_map<int, Connection> connections_;

    void handleNewConnection();
    
    void handleClientData(int fd);//接收：循环 recv → 追加 read_buffer

    void handleWritable(int fd);//发送：从 write_buffer 取数据 → send

    static constexpr int MAX_EVENTS = 1024;

};


#endif