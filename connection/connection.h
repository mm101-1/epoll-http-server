#ifndef CONNECTION_H
#define CONNECTION_H

#include <string>

struct Connection
{
    int    fd;
    std::string client_ip;
    int client_port;

    std::string read_buffer;   // 接收缓冲区：存从客户端读到的数据（还没解析完的）
    std::string write_buffer; // 发送缓冲区：存要发给客户端的数据（还没发完的）

    
    Connection(int _fd, const std::string &ip, int port)
        : fd(_fd), client_ip(ip), client_port(port){}
};

#endif